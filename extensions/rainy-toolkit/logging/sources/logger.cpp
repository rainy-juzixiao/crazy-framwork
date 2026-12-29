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
#include <rainy/logging/implements.hpp>
#include <rainy/logging/logger.hpp>

#include <chrono>
#include <rainy/core/layer.hpp>

namespace rainy::logging::implements {
    namespace {
        rain_fn ascii_lower(char ch) noexcept -> char {
            return ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : ch;
        }

        rain_fn equals_ignore_case(string_view text, string_view expected) noexcept -> bool {
            if (text.size() != expected.size()) {
                return false;
            }
            for (std::size_t i = 0; i < text.size(); ++i) {
                if (ascii_lower(text[i]) != ascii_lower(expected[i])) {
                    return false;
                }
            }
            return true;
        }
    }

    rain_fn equals_ignoring_case(string_view text, string_view expected) noexcept -> bool {
        return equals_ignore_case(text, expected);
    }

    rain_fn unix_time_ms_now() noexcept -> long long {
        const auto now = std::chrono::system_clock::now();
        return std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    }
}

namespace rainy::logging {
    rain_fn level_name(level value) noexcept -> string_view {
        switch (value) {
            case level::trace:
                return "TRACE";
            case level::debug:
                return "DEBUG";
            case level::info:
                return "INFO";
            case level::warn:
                return "WARN";
            case level::error:
                return "ERROR";
            case level::fatal:
                return "FATAL";
            case level::off:
                return "OFF";
        }
        return "UNKNOWN";
    }

    rain_fn try_parse_level(string_view text, level &out) noexcept -> bool {
        static constexpr struct {
            const char *name;
            level value;
        } names[] = {
            {"trace", level::trace}, {"debug", level::debug}, {"info", level::info}, {"warn", level::warn},
            {"error", level::error}, {"fatal", level::fatal}, {"off", level::off},
        };
        for (const auto &entry: names) {
            if (implements::equals_ignoring_case(text, entry.name)) {
                out = entry.value;
                return true;
            }
        }
        return false;
    }

    logger::logger(shared_ptr<implements::logger_state> state) : state_(rainy::utility::move(state)) {
    }

    rain_fn logger::name() const noexcept -> string_view {
        if (!state_) {
            return {};
        }
        return string_view{state_->name.data(), state_->name.size()};
    }

    rain_fn logger::enabled(level severity) const noexcept -> bool {
        if (!state_) {
            return false;
        }
        const auto value = static_cast<unsigned char>(severity);
        if (value >= static_cast<unsigned char>(level::off)) {
            return false;
        }
        return value >= state_->threshold.load(rainy::core::concurrency::memory_order_acquire);
    }

    rain_fn logger::write(level severity, string_view message, source_location where) const noexcept -> void {
        if (!enabled(severity) || !state_) {
            return;
        }
        // logger_state owns logging_state for its whole lifetime (the owner
        // member is never reset), so the raw pointer stays valid while this
        // logger handle is alive and avoids a refcount round-trip per event.
        auto *owner = state_->owner.get();
        if (owner == nullptr) {
            return;
        }
        if (!owner->accepting()) {
            owner->note_dropped();
            return;
        }
        try {
            log_record record;
            record.severity = severity;
            record.unix_time_ms = implements::unix_time_ms_now();
            record.thread_id = rainy::core::layer::get_thread_id();
            record.category = state_->name;
            record.message = string(message);
            if (const char *file = where.file_name(); file != nullptr) {
                record.file = string(file);
            }
            if (const char *function = where.function_name(); function != nullptr) {
                record.function = string(function);
            }
            record.line = where.line();
            owner->submit(rainy::utility::move(record));
        } catch (...) {
            // Allocation failure while building the owned record must never
            // escape a noexcept logging call.
            owner->report_format_error();
        }
    }

    rain_fn logger::write_owned(level severity, string message, source_location where) const noexcept -> void {
        if (!state_) {
            return;
        }
        auto *owner = state_->owner.get();
        if (owner == nullptr) {
            return;
        }
        if (!owner->accepting()) {
            owner->note_dropped();
            return;
        }
        try {
            log_record record;
            record.severity = severity;
            record.unix_time_ms = implements::unix_time_ms_now();
            record.thread_id = rainy::core::layer::get_thread_id();
            record.category = state_->name;
            record.message = rainy::utility::move(message);
            if (const char *file = where.file_name(); file != nullptr) {
                record.file = string(file);
            }
            if (const char *function = where.function_name(); function != nullptr) {
                record.function = string(function);
            }
            record.line = where.line();
            owner->submit(rainy::utility::move(record));
        } catch (...) {
            owner->report_format_error();
        }
    }

    rain_fn logger::report_format_error() const noexcept -> void {
        if (state_ && state_->owner.get() != nullptr) {
            state_->owner.get()->report_format_error();
        }
    }
}
