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
#ifndef RAINY_LOGGING_RECORD_HPP
#define RAINY_LOGGING_RECORD_HPP

#include <rainy/core/container/optional.hpp>
#include <rainy/core/diagnostics/source_location.hpp>
#include <rainy/core/functional/delegate.hpp>
#include <rainy/core/memory/shared_ptr.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/string.hpp>
#include <rainy/core/text/string_view.hpp>
#include <rainy/logging/platform.hpp>

namespace rainy::logging {
    using rainy::core::diagnostics::source_location;
    using rainy::core::text::string;
    using rainy::core::text::string_view;

    template <typename T>
    using shared_ptr = rainy::core::memory::shared_ptr<T>;

    // Ordered from most verbose to most severe. OFF is a threshold only and is
    // never emitted as a record severity.
    enum class level : unsigned char {
        trace,
        debug,
        info,
        warn,
        error,
        fatal,
        off
    };

    RAINY_NODISCARD RAINY_LOGGING_API rain_fn level_name(level value) noexcept -> string_view;
    // Case-insensitive. Invalid names return false and leave out unchanged.
    RAINY_NODISCARD RAINY_LOGGING_API rain_fn try_parse_level(string_view text, level &out) noexcept -> bool;

    // An owned, self-contained event shared by every destination.
    struct log_record {
        level severity{level::info};
        long long unix_time_ms{};
        unsigned long long thread_id{};
        string category;
        string message;
        string file;
        string function;
        unsigned int line{};
    };

    struct log_statistics {
        unsigned long long accepted{};
        unsigned long long dropped{};
        unsigned long long format_errors{};
        unsigned long long appender_errors{};
    };

    enum class overflow_policy : unsigned char {
        block,
        drop_newest
    };

    // Optional exact-name level lookup supplied by the hosting application.
    // An empty optional means the category has no explicit configured level.
    using category_level_lookup = rainy::functional::delegate<rainy::core::container::optional<level>(string_view)>;

    struct logging_options {
        category_level_lookup category_lookup{};
        bool console_json{false};
        bool file_json{false};
        level root_level{level::info};
        bool console_enabled{true};
        level console_threshold{level::trace};
        level file_threshold{level::trace};
        string file_name; // non-empty enables the file destination
        string console_pattern{"%d [%t] %-5p %c - %m%n"};
        string file_pattern{"%d [%t] %-5p %c - %m%n"};
        unsigned long long max_file_size{10ULL * 1024 * 1024};
        unsigned int max_files{5}; // number of history files
        bool asynchronous{false};
        unsigned int queue_capacity{4096};
        overflow_policy overflow{overflow_policy::block};
    };
}

#endif
