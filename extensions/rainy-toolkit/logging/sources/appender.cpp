/*
 * Copyright 2027 rainy-juzixiao
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */
#include <rainy/core/platform.hpp>
#include <rainy/logging/appender.hpp>
#include <rainy/logging/implements.hpp>
#include <rainy/logging/implements/file_io.hpp>

#include <cstdio>
#include <rainy/core/memory/shared_ptr.hpp>
#include <rainy/core/text/print.hpp>
#include <rainy/foundation/io/buffer.hpp>
#include <rainy/foundation/io/filesystem.hpp>
#include <rainy/foundation/io/filesystem/random_access_file.hpp>
#include <system_error>

namespace rainy::logging::implements {
    rain_fn write_all_bytes(file_write_target &target, std::uint64_t offset, const void *data, std::size_t size) -> std::size_t {
        const auto *bytes = static_cast<const char *>(data);
        std::size_t written = 0;
        while (written < size) {
            bool failed = false;
            const std::size_t remaining = size - written;
            const std::size_t count = target.write_some(offset + written, bytes + written, remaining, failed);
            if (count > 0 && count <= remaining) {
                written += count;
            }
            if (failed || count == 0 || count > remaining) {
                return written;
            }
        }
        return written;
    }

    namespace {
        namespace fs = rainy::foundation::io::filesystem;
        namespace io = rainy::foundation::io;

        rain_fn is_emittable(level severity) noexcept -> bool {
            return static_cast<unsigned char>(severity) < static_cast<unsigned char>(level::off);
        }

        class console_appender final : public appender {
        public:
            console_appender(shared_ptr<formatter> format, level threshold) :
                formatter_(rainy::utility::move(format)), threshold_(threshold) {
            }

            rain_fn append(const log_record &record) -> void override {
                if (!is_emittable(record.severity) ||
                    static_cast<unsigned char>(record.severity) < static_cast<unsigned char>(threshold_)) {
                    return;
                }
                string text;
                try {
                    text = formatter_->format(record);
                } catch (...) {
                    throw implements::formatter_failure{};
                }
                FILE *stream =
                    static_cast<unsigned char>(record.severity) >= static_cast<unsigned char>(level::error) ? stderr : stdout;
                auto arg_store = rainy::core::text::make_format_args(text);
                rainy::core::text::vprint_unicode_locking(stream, "{}", rainy::core::text::format_args(arg_store));
            }

            rain_fn flush() -> void override {
                std::fflush(stdout);
                std::fflush(stderr);
            }

        private:
            shared_ptr<formatter> formatter_;
            level threshold_;
        };

        class random_access_write_target final : public implements::file_write_target {
        public:
            explicit random_access_write_target(io::filesystem::random_access_file &file) : file_(file) {
            }

            rain_fn write_some(std::uint64_t offset, const void *data, std::size_t size, bool &failed) -> std::size_t override {
                std::error_code error;
                const std::size_t count = file_.write_some_at(offset, io::const_buffer(data, size), error);
                failed = static_cast<bool>(error);
                return count;
            }

        private:
            io::filesystem::random_access_file &file_;
        };

        class file_appender final : public appender {
        public:
            file_appender(string_view file_name, shared_ptr<formatter> format, level threshold, unsigned long long max_file_size,
                          unsigned int max_files) :
                file_(io_context_), path_(file_name), formatter_(rainy::utility::move(format)), threshold_(threshold),
                max_file_size_(max_file_size), max_files_(max_files) {
            }

            rain_fn append(const log_record &record) -> void override {
                if (!is_emittable(record.severity) ||
                    static_cast<unsigned char>(record.severity) < static_cast<unsigned char>(threshold_)) {
                    return;
                }
                rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> guard(mutex_);
                string text;
                try {
                    text = formatter_->format(record);
                } catch (...) {
                    throw implements::formatter_failure{};
                }
                ensure_open_locked();
                if (max_file_size_ != 0 && current_size_ != 0 &&
                    (current_size_ >= max_file_size_ || text.size() > max_file_size_ - current_size_)) {
                    rotate_locked();
                }
                write_locked(text);
            }

            rain_fn flush() -> void override {
                // random_access_file has no user-space write buffer and Rainy
                // exposes no fsync-style durability call here. The file
                // appender therefore has nothing to flush; the dispatch
                // barrier still guarantees earlier events have been written.
                rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> guard(mutex_);
            }

        private:
            rain_fn numbered_path(unsigned int index) const -> fs::path {
                fs::path result = path_;
                if (index == 0) {
                    return result;
                }
                const string suffix = rainy::core::text::format(".{}", index);
                result += fs::path{suffix};
                return result;
            }

            rain_fn ensure_open_locked() -> void {
                if (file_.is_open()) {
                    return;
                }
                std::error_code error;
                const fs::path parent = path_.parent_path();
                if (!parent.empty()) {
                    fs::create_directories(parent, error);
                    if (error) {
                        implements::throw_runtime_error("Failed to create the log directory.");
                    }
                }
                error.clear();
                error = file_.open(path_, fs::open_mode::read_write | fs::open_mode::create);
                if (error) {
                    implements::throw_runtime_error("Failed to open the log file.");
                }
                std::error_code size_error;
                const std::uint64_t size = file_.size(size_error);
                if (size_error) {
                    file_.close();
                    implements::throw_runtime_error("Failed to determine the log file size.");
                }
                current_size_ = size;
            }

            rain_fn write_locked(const string &text) -> void {
                random_access_write_target target(file_);
                const std::size_t total = implements::write_all_bytes(target, current_size_, text.data(), text.size());
                current_size_ += total;
                if (total != text.size()) {
                    implements::throw_runtime_error("Failed to write the log file.");
                }
            }

            rain_fn rotate_locked() -> void {
                file_.close();
                std::error_code error;
                if (max_files_ == 0) {
                    error.clear();
                    fs::remove(path_, error);
                    if (error) {
                        implements::throw_runtime_error("Failed to remove the rotated log file.");
                    }
                    current_size_ = 0;
                    ensure_open_locked();
                    return;
                }
                for (unsigned int index = max_files_; index > 0; --index) {
                    const fs::path source = numbered_path(index - 1);
                    const fs::path target = numbered_path(index);
                    error.clear();
                    const bool target_exists = fs::exists(target, error);
                    if (error) {
                        implements::throw_runtime_error("Failed to inspect the rotated log file.");
                    }
                    if (target_exists) {
                        error.clear();
                        fs::remove(target, error);
                        if (error) {
                            implements::throw_runtime_error("Failed to remove the rotated log file.");
                        }
                    }
                    error.clear();
                    const bool source_exists = fs::exists(source, error);
                    if (error) {
                        implements::throw_runtime_error("Failed to inspect the log file to rotate.");
                    }
                    if (source_exists) {
                        error.clear();
                        fs::rename(source, target, error);
                        if (error) {
                            implements::throw_runtime_error("Failed to rotate the log file.");
                        }
                    }
                }
                current_size_ = 0;
                ensure_open_locked();
            }

            io::io_context io_context_;
            fs::random_access_file file_;
            fs::path path_;
            shared_ptr<formatter> formatter_;
            level threshold_;
            unsigned long long max_file_size_;
            unsigned int max_files_;
            std::uint64_t current_size_{0};
            rainy::foundation::concurrency::mutex mutex_;
        };

        rain_fn require_valid_threshold(level threshold, const char *owner) -> void {
            if (static_cast<unsigned char>(threshold) > static_cast<unsigned char>(level::off)) {
                const auto message = rainy::core::text::format("{} requires a valid logging level.", owner);
                implements::throw_logic_error(message.c_str());
            }
        }
    }
}

namespace rainy::logging {
    rain_fn make_console_appender(shared_ptr<formatter> format, level threshold) -> shared_ptr<appender> {
        if (!format) {
            implements::throw_logic_error("A console appender requires a formatter.");
        }
        implements::require_valid_threshold(threshold, "A console appender");
        return rainy::core::memory::make_shared<implements::console_appender>(rainy::utility::move(format), threshold);
    }

    rain_fn make_file_appender(string_view file_name, shared_ptr<formatter> format, level threshold, unsigned long long max_file_size,
                               unsigned int max_files) -> shared_ptr<appender> {
        if (file_name.empty()) {
            implements::throw_logic_error("A file appender requires a non-empty file name.");
        }
        if (!format) {
            implements::throw_logic_error("A file appender requires a formatter.");
        }
        implements::require_valid_threshold(threshold, "A file appender");
        return rainy::core::memory::make_shared<implements::file_appender>(file_name, rainy::utility::move(format), threshold,
                                                                           max_file_size, max_files);
    }
}
