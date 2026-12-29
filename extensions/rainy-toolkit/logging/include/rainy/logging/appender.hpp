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
#ifndef RAINY_LOGGING_APPENDER_HPP
#define RAINY_LOGGING_APPENDER_HPP

#include <rainy/core/platform.hpp>
#include <rainy/logging/formatter.hpp>

namespace rainy::logging {
    class appender {
    public:
        virtual ~appender() = default;
        virtual rain_fn append(const log_record &record) -> void = 0;
        virtual rain_fn flush() -> void = 0;
    };

    RAINY_NODISCARD RAINY_LOGGING_API rain_fn make_console_appender(shared_ptr<formatter> format, level threshold = level::trace)
        -> shared_ptr<appender>;
    RAINY_NODISCARD RAINY_LOGGING_API rain_fn make_file_appender(string_view file_name, shared_ptr<formatter> format,
                                                                 level threshold = level::trace,
                                                                 unsigned long long max_file_size = 10ULL * 1024 * 1024,
                                                                 unsigned int max_files = 5) -> shared_ptr<appender>;
}

#endif
