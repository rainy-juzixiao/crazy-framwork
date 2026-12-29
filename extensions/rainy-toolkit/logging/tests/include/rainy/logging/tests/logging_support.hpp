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
#ifndef RAINY_LOGGING_TESTS_LOGGING_SUPPORT_HPP
#define RAINY_LOGGING_TESTS_LOGGING_SUPPORT_HPP

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <rainy/core/collections/vector.hpp>
#include <rainy/core/concurrency/atomic.hpp>
#include <rainy/core/layer.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/format.hpp>
#include <rainy/foundation/concurrency/mutex.hpp>
#include <rainy/foundation/io/filesystem.hpp>
#include <rainy/foundation/io/filesystem/random_access_file.hpp>
#include <rainy/logging/logging.hpp>
#include <system_error>

namespace logging_test {
    using namespace rainy::logging;
    using rainy::core::memory::make_shared;
    namespace fs = rainy::foundation::io::filesystem;

    inline rain_fn view(const string &text) noexcept -> string_view {
        return string_view{text.data(), text.size()};
    }

    inline rain_fn contains(string_view text, string_view needle) noexcept -> bool {
        return text.find(needle) != string_view::npos;
    }

    inline rain_fn equal(string_view text, string_view expected) noexcept -> bool {
        return text == expected;
    }

    RAINY_NORETURN inline rain_fn fail(const char *message) -> void {
        std::fprintf(stderr, "FAILED: %s\n", message);
        std::fflush(stderr);
        std::exit(1);
    }

    inline rain_fn require(bool condition, const char *message) -> void {
        if (!condition) {
            fail(message);
        }
    }

    inline rain_fn monotonic_ms() noexcept -> unsigned long long {
        const auto now =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        return static_cast<unsigned long long>(now);
    }

    inline rain_fn monotonic_ns() noexcept -> unsigned long long {
        const auto now =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        return static_cast<unsigned long long>(now);
    }

    class counting_formatter final : public formatter {
    public:
        explicit counting_formatter(shared_ptr<formatter> inner) : inner_(rainy::utility::move(inner)) {
        }

        rain_fn format(const log_record &record) const -> string override {
            calls_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
            return inner_->format(record);
        }

        shared_ptr<formatter> inner_;
        mutable rainy::core::concurrency::atomic<unsigned long long> calls_{0};
    };

    class capture_appender final : public appender {
    public:
        explicit capture_appender(shared_ptr<formatter> format = {}) : formatter_(rainy::utility::move(format)) {
        }

        rain_fn append(const log_record &record) -> void override {
            rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> guard(mutex_);
            records_.push_back(record);
            if (formatter_) {
                lines_.push_back(formatter_->format(record));
            }
            append_calls_ += 1;
        }

        rain_fn flush() -> void override {
            rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> guard(mutex_);
            flush_calls_ += 1;
        }

        RAINY_NODISCARD rain_fn count() const -> std::size_t {
            rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> guard(mutex_);
            return records_.size();
        }

        RAINY_NODISCARD rain_fn snapshot() const -> rainy::core::collections::vector<log_record> {
            rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> guard(mutex_);
            return records_;
        }

        RAINY_NODISCARD rain_fn line_snapshot() const -> rainy::core::collections::vector<string> {
            rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> guard(mutex_);
            return lines_;
        }

        RAINY_NODISCARD rain_fn append_calls() const -> unsigned long long {
            rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> guard(mutex_);
            return append_calls_;
        }

        RAINY_NODISCARD rain_fn flush_calls() const -> unsigned long long {
            rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> guard(mutex_);
            return flush_calls_;
        }

    private:
        shared_ptr<formatter> formatter_;
        mutable rainy::foundation::concurrency::mutex mutex_;
        rainy::core::collections::vector<log_record> records_;
        rainy::core::collections::vector<string> lines_;
        unsigned long long append_calls_{0};
        unsigned long long flush_calls_{0};
    };

    inline rain_fn make_temp_directory(const char *suffix) -> string {
        std::error_code error;
        const fs::path root = fs::temp_directory_path(error);
        require(!error, "failed to query temporary directory");
        const fs::path directory =
            root / rainy::core::text::format("rainy_logging_{}_{}", string_view{suffix}, monotonic_ns());
        fs::create_directories(directory, error);
        require(!error, "failed to create temporary directory");
        return directory.string();
    }

    inline rain_fn join_path(const string &directory, const char *name) -> string {
        return (fs::path{directory} / name).string();
    }

    inline rain_fn cleanup_directory(const string &directory) -> void {
        std::error_code error;
        fs::remove_all(fs::path{directory}, error);
    }

    inline rain_fn read_text_file(const string &file_name) -> string {
        rainy::foundation::io::io_context context;
        rainy::foundation::io::filesystem::random_access_file file(context, fs::path{file_name}, fs::open_mode::read_only);
        std::error_code error;
        const std::uint64_t size = file.size(error);
        require(!error, "failed to query test file size");
        string result;
        result.resize(static_cast<std::size_t>(size));
        std::uint64_t offset = 0;
        while (offset < size) {
            const std::size_t count = file.read_some_at(
                offset, rainy::foundation::io::mutable_buffer(result.data() + offset, static_cast<std::size_t>(size - offset)), error);
            require(!error && count > 0, "failed to read test file");
            offset += count;
        }
        return result;
    }

    inline rain_fn file_exists(const string &file_name) -> bool {
        std::error_code error;
        return fs::exists(fs::path{file_name}, error) && !error;
    }
}

#endif
