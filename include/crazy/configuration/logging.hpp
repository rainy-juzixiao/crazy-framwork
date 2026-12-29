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
#ifndef CRAZY_CONFIGURATION_LOGGING_HPP
#define CRAZY_CONFIGURATION_LOGGING_HPP

#include <crazy/configuration/environment.hpp>
#include <rainy/core/container/optional.hpp>
#include <rainy/core/diagnostics/exceptions.hpp>
#include <rainy/core/functional/delegate.hpp>
#include <rainy/core/memory/shared_ptr.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/format.hpp>
#include <rainy/logging/record.hpp>

namespace crazy::configuration {
    // Crazy-side Spring Boot style adapter. It parses the logging.* keys into
    // the configuration-independent Rainy logging options. The returned
    // category lookup owns a copy of source, so it never borrows a stack
    // environment or references any external configuration object.
    RAINY_NODISCARD inline rain_fn make_logging_options(const environment &source) -> rainy::logging::logging_options {
        using rainy::core::text::string;
        using rainy::core::text::string_view;
        using rainy::logging::level;
        using rainy::logging::overflow_policy;

        rainy::logging::logging_options options;

        auto equals_ignore_case = [](string_view left, string_view right) noexcept {
            if (left.size() != right.size()) {
                return false;
            }
            for (std::size_t i = 0; i < left.size(); ++i) {
                char l = left[i];
                char r = right[i];
                if (l >= 'A' && l <= 'Z') {
                    l = static_cast<char>(l - 'A' + 'a');
                }
                if (r >= 'A' && r <= 'Z') {
                    r = static_cast<char>(r - 'A' + 'a');
                }
                if (l != r) {
                    return false;
                }
            }
            return true;
        };

        auto read = [&source](const char *key, auto fallback) -> decltype(fallback) {
            using value_type = decltype(fallback);
            try {
                return source.get<value_type>(key, fallback);
            } catch (const rainy::core::exceptions::logic::logic_error &error) {
                const auto message = rainy::core::text::format("Invalid value for logging key '{}': {}", key, error.what());
                rainy::core::exceptions::throw_exception(rainy::core::exceptions::logic::logic_error{message.c_str()});
            }
            return fallback;
        };

        auto read_level = [&source](const char *key, level fallback) -> level {
            if (const auto value = source.find(key)) {
                const string resolved = source.resolve(*value);
                level parsed{};
                if (!rainy::logging::try_parse_level(string_view{resolved.data(), resolved.size()}, parsed)) {
                    const auto message = rainy::core::text::format("Invalid logging level for '{}': '{}'.", key,
                                                                   string_view{resolved.data(), resolved.size()});
                    rainy::core::exceptions::throw_exception(rainy::core::exceptions::logic::logic_error{message.c_str()});
                }
                return parsed;
            }
            return fallback;
        };

        auto read_format = [&source, &equals_ignore_case](const char *key) -> bool {
            if (const auto value = source.find(key)) {
                const string resolved = source.resolve(*value);
                const string_view text{resolved.data(), resolved.size()};
                if (equals_ignore_case(text, "json")) {
                    return true;
                }
                if (equals_ignore_case(text, "pattern") || resolved.empty()) {
                    return false;
                }
                const auto message = rainy::core::text::format("Unsupported structured logging format for '{}': '{}'.", key, text);
                rainy::core::exceptions::throw_exception(rainy::core::exceptions::logic::logic_error{message.c_str()});
            }
            return false;
        };

        options.root_level = read_level("logging.level.root", options.root_level);
        options.console_enabled = read("logging.console.enabled", options.console_enabled);
        options.console_threshold = read_level("logging.threshold.console", options.console_threshold);
        options.file_threshold = read_level("logging.threshold.file", options.file_threshold);
        options.file_name = read("logging.file.name", options.file_name);
        options.console_pattern = read("logging.pattern.console", options.console_pattern);
        options.file_pattern = read("logging.pattern.file", options.file_pattern);
        options.max_file_size = read("logging.file.max-size", options.max_file_size);
        options.max_files = read("logging.file.max-history", options.max_files);
        options.asynchronous = read("logging.async.enabled", options.asynchronous);
        options.queue_capacity = read("logging.async.queue-capacity", options.queue_capacity);
        if (const auto value = source.find("logging.async.overflow")) {
            const string resolved = source.resolve(*value);
            const string_view text{resolved.data(), resolved.size()};
            if (equals_ignore_case(text, "block")) {
                options.overflow = overflow_policy::block;
            } else if (equals_ignore_case(text, "drop_newest") || equals_ignore_case(text, "drop-newest")) {
                options.overflow = overflow_policy::drop_newest;
            } else {
                const auto message =
                    rainy::core::text::format("Invalid logging.async.overflow value '{}'; expected 'block' or 'drop_newest'.", text);
                rainy::core::exceptions::throw_exception(rainy::core::exceptions::logic::logic_error{message.c_str()});
            }
        }
        options.console_json = read_format("logging.structured.format.console");
        options.file_json = read_format("logging.structured.format.file");

        auto owned = rainy::core::memory::make_shared<environment>(source);
        options.category_lookup = [owned](string_view category) -> rainy::core::container::optional<level> {
            const string key = rainy::core::text::format("logging.level.{}", category);
            if (const auto value = owned->find(string_view{key.data(), key.size()})) {
                const string resolved = owned->resolve(*value);
                level parsed{};
                if (!rainy::logging::try_parse_level(string_view{resolved.data(), resolved.size()}, parsed)) {
                    const auto message =
                        rainy::core::text::format("Invalid logging level for '{}': '{}'.", string_view{key.data(), key.size()},
                                                  string_view{resolved.data(), resolved.size()});
                    rainy::core::exceptions::throw_exception(rainy::core::exceptions::logic::logic_error{message.c_str()});
                }
                return rainy::core::container::optional<level>{parsed};
            }
            return {};
        };
        return options;
    }
}

#endif
