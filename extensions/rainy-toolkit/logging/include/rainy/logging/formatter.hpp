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
#ifndef RAINY_LOGGING_FORMATTER_HPP
#define RAINY_LOGGING_FORMATTER_HPP

#include <rainy/core/platform.hpp>
#include <rainy/logging/record.hpp>

namespace rainy::logging {
    class formatter {
    public:
        virtual ~formatter() = default;
        RAINY_NODISCARD virtual rain_fn format(const log_record &record) const -> string = 0;
    };

    // Built-in pattern formatter. The pattern is compiled once; unsupported
    // directives throw a Rainy logic_error when the formatter is created.
    RAINY_NODISCARD RAINY_LOGGING_API rain_fn make_pattern_formatter(string_view pattern) -> shared_ptr<formatter>;
    // One valid UTF-8 JSON object per record, terminated by a newline.
    RAINY_NODISCARD RAINY_LOGGING_API rain_fn make_json_formatter() -> shared_ptr<formatter>;
}

#endif
