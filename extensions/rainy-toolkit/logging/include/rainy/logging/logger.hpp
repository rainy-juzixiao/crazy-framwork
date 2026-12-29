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
#ifndef RAINY_LOGGING_LOGGER_HPP
#define RAINY_LOGGING_LOGGER_HPP

#include <rainy/core/platform.hpp>
#include <rainy/core/text/format.hpp>
#include <rainy/logging/record.hpp>

namespace rainy::logging {
    class RAINY_LOGGING_API logging_system;
}

namespace rainy::logging::implements {
    class logger_state;
    class logging_state;
}

namespace rainy::logging {

    // Lightweight, copyable handle to a cached category state. The cached
    // threshold is an atomic so the disabled fast path allocates nothing.
    class RAINY_LOGGING_API logger {
    public:
        RAINY_NODISCARD rain_fn name() const noexcept -> string_view;
        RAINY_NODISCARD rain_fn enabled(level severity) const noexcept -> bool;

        // Raw message, never interpreted as a format string. source_location
        // is optional and captured only when explicitly passed.
        rain_fn write(level severity, string_view message, source_location where = {}) const noexcept -> void;

        template <typename... Args>
            requires(sizeof...(Args) > 0)
        rain_fn log(level severity, string_view fmt, const Args &...args) const noexcept -> void {
            if (!enabled(severity)) {
                return;
            }
            try {
                write_owned(severity, rainy::core::text::format(fmt, args...));
            } catch (...) {
                report_format_error();
            }
        }

        // The following six groups are complete: without arguments they go
        // straight to write, with arguments through log.
        rain_fn trace(string_view message) const noexcept -> void {
            write(level::trace, message);
        }
        template <typename... Args>
            requires(sizeof...(Args) > 0)
        rain_fn trace(string_view fmt, const Args &...args) const noexcept -> void {
            log(level::trace, fmt, args...);
        }

        rain_fn debug(string_view message) const noexcept -> void {
            write(level::debug, message);
        }
        template <typename... Args>
            requires(sizeof...(Args) > 0)
        rain_fn debug(string_view fmt, const Args &...args) const noexcept -> void {
            log(level::debug, fmt, args...);
        }

        rain_fn info(string_view message) const noexcept -> void {
            write(level::info, message);
        }
        template <typename... Args>
            requires(sizeof...(Args) > 0)
        rain_fn info(string_view fmt, const Args &...args) const noexcept -> void {
            log(level::info, fmt, args...);
        }

        rain_fn warn(string_view message) const noexcept -> void {
            write(level::warn, message);
        }
        template <typename... Args>
            requires(sizeof...(Args) > 0)
        rain_fn warn(string_view fmt, const Args &...args) const noexcept -> void {
            log(level::warn, fmt, args...);
        }

        rain_fn error(string_view message) const noexcept -> void {
            write(level::error, message);
        }
        template <typename... Args>
            requires(sizeof...(Args) > 0)
        rain_fn error(string_view fmt, const Args &...args) const noexcept -> void {
            log(level::error, fmt, args...);
        }

        rain_fn fatal(string_view message) const noexcept -> void {
            write(level::fatal, message);
        }
        template <typename... Args>
            requires(sizeof...(Args) > 0)
        rain_fn fatal(string_view fmt, const Args &...args) const noexcept -> void {
            log(level::fatal, fmt, args...);
        }

        // Explicit caller location; templates still check enabled() first.
        template <typename... Args>
            requires(sizeof...(Args) > 0)
        rain_fn log_at(level severity, source_location where, string_view fmt, const Args &...args) const noexcept -> void {
            if (!enabled(severity)) {
                return;
            }
            try {
                write_owned(severity, rainy::core::text::format(fmt, args...), where);
            } catch (...) {
                report_format_error();
            }
        }

    private:
        friend class logging_system;
        explicit logger(shared_ptr<implements::logger_state> state);
        // Moves an already formatted message into the owned record, avoiding
        // a second message allocation and copy on the enabled path.
        rain_fn write_owned(level severity, string message, source_location where = {}) const noexcept -> void;
        rain_fn report_format_error() const noexcept -> void;
        shared_ptr<implements::logger_state> state_;
    };
}

#endif
