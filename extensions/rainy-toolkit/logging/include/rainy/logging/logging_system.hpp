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
#ifndef RAINY_LOGGING_LOGGING_SYSTEM_HPP
#define RAINY_LOGGING_LOGGING_SYSTEM_HPP

#include <rainy/core/platform.hpp>
#include <rainy/logging/logger.hpp>
#include <rainy/logging/record.hpp>

namespace rainy::logging::implements {
    class logging_state;
}

namespace rainy::logging {
    class RAINY_LOGGING_API logging_system {
    public:
        logging_system();
        ~logging_system();
        logging_system(const logging_system &) = delete;
        logging_system &operator=(const logging_system &) = delete;
        RAINY_NODISCARD static rain_fn instance() -> logging_system &;

        // Configuration is only allowed before start. A default-constructed
        // system already writes synchronously to the console.
        rain_fn configure(const logging_options &options) -> void;
        rain_fn add_appender(shared_ptr<appender> target) -> void; // before start
        // Levels may be adjusted after start; repeated calls replace the
        // previous explicit setting for the same name.
        rain_fn set_level(string_view category, level threshold) -> void;
        RAINY_NODISCARD rain_fn effective_level(string_view category) const -> level;
        RAINY_NODISCARD rain_fn get_logger(string_view category) -> logger;
        RAINY_NODISCARD rain_fn statistics() const noexcept -> log_statistics;
        rain_fn start() -> void;
        rain_fn flush() -> void;
        rain_fn shutdown() noexcept -> void;

    private:
        shared_ptr<implements::logging_state> state_;
    };

    RAINY_NODISCARD RAINY_LOGGING_API rain_fn get_logger(string_view category) -> logger;
}

#endif
