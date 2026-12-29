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
#ifndef CRAZY_CONFIGURATION_ENVIRONMENT_HPP
#define CRAZY_CONFIGURATION_ENVIRONMENT_HPP

#include <rainy/core/collections/vector.hpp>
#include <rainy/core/container/optional.hpp>
#include <rainy/core/diagnostics/exceptions.hpp>
#include <rainy/core/layer.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/charconv.hpp>
#include <rainy/core/text/format.hpp>
#include <rainy/core/text/string.hpp>
#include <rainy/core/text/string_view.hpp>
#include <rainy/core/type_traits.hpp>
#include <rainy/foundation/io/filesystem.hpp>
#include <rainy/foundation/io/filesystem/random_access_file.hpp>
#include <rainy/foundation/willow/ini.hpp>
#include <rainy/foundation/willow/yaml.hpp>

namespace crazy::configuration {
    using rainy::core::text::string;
    using rainy::core::text::string_view;
    namespace fs = rainy::foundation::io::filesystem;
    namespace willow = rainy::foundation::willow;

    RAINY_NORETURN inline rain_fn configuration_error(const char *message) -> void {
        rainy::core::exceptions::throw_exception(rainy::core::exceptions::logic::logic_error{message});
    }

    template <typename T>
    concept config_scalar =
        !rainy::type_traits::properties::is_const_v<T> &&
        (rainy::type_traits::type_relations::is_same_v<T, string> || rainy::type_traits::primary_types::is_integral_v<T> ||
         rainy::type_traits::primary_types::is_floating_point_v<T>);

    template <config_scalar T>
    rain_fn convert(string_view text) -> T {
        if constexpr (rainy::type_traits::type_relations::is_same_v<T, string>) {
            return string(text);
        } else if constexpr (rainy::type_traits::type_relations::is_same_v<T, bool>) {
            if (text == "true" || text == "1") {
                return true;
            }
            if (text == "false" || text == "0") {
                return false;
            }
            configuration_error("Invalid boolean configuration value.");
        } else {
            T value{};
            const auto result = rainy::core::text::from_chars(text.data(), text.data() + text.size(), value);
            if (!result || result.ptr != text.data() + text.size()) {
                configuration_error("Invalid numeric configuration value.");
            }
            return value;
        }
    }

    class environment {
    public:
        using property_value = rainy::core::container::optional<string>;

        rain_fn load_yaml(string_view source) -> void {
            const auto doc = willow::yaml::parse(source);
            if (!doc.is_object()) {
                configuration_error("Configuration YAML must contain a mapping.");
            }
            flatten(doc, "");
        }

        // Willow's INI reader accepts the key=value subset of application.properties.
        rain_fn load_properties(string_view source) -> void {
            const auto doc = willow::ini::parse(source);
            if (!doc.is_object()) {
                configuration_error("Configuration properties must contain key/value pairs.");
            }
            flatten(doc, "");
        }

        rain_fn load_directory(const fs::path &directory = ".") -> void {
            for (const char *name: {"application.yml", "application.yaml", "application.properties"}) {
                const auto path = directory / name;
                if (!fs::exists(path)) {
                    continue;
                }
                const auto source = read_file(path);
                if (string_view{name} == "application.properties") {
                    load_properties(source);
                } else {
                    load_yaml(source);
                }
            }
        }

        static rain_fn load_defaults() -> environment {
            environment result;
            result.load_directory();
            result.load_directory("config");
            return result;
        }

        rain_fn override_property(string_view key, string_view value) -> void {
            put(overrides_, key, value);
        }

        RAINY_NODISCARD rain_fn find(string_view key) const -> property_value {
            if (auto value = find_in(overrides_, key)) {
                return value;
            }
            string env_key(key);
            for (auto &ch: env_key) {
                if (ch >= 'a' && ch <= 'z') {
                    ch = static_cast<char>(ch - 'a' + 'A');
                } else if (ch == '.') {
                    ch = '_';
                }
            }
            char buffer[8192]{};
            if (rainy::core::layer::query_environment(env_key.c_str(), buffer, sizeof(buffer))) {
                return string(buffer);
            }
            return find_in(files_, key);
        }

        template <config_scalar T>
        rain_fn get(string_view key) const -> T {
            const auto value = find(key);
            if (!value) {
                configuration_error("Required configuration property is missing.");
            }
            return convert<T>(resolve(*value));
        }

        template <config_scalar T>
        rain_fn get(string_view key, T fallback) const -> T {
            const auto value = find(key);
            return value ? convert<T>(resolve(*value)) : rainy::utility::move(fallback);
        }

        RAINY_NODISCARD rain_fn resolve(string_view expression) const -> string {
            return resolve_impl(expression, 0);
        }

    private:
        struct entry {
            string key;
            string value;
        };
        using source = rainy::core::collections::vector<entry>;

        static rain_fn put(source &entries, string_view key, string_view value) -> void {
            for (auto &entry: entries) {
                if (string_view{entry.key.data(), entry.key.size()} == key) {
                    entry.value = string(value);
                    return;
                }
            }
            entries.emplace_back(entry{string(key), string(value)});
        }

        static rain_fn find_in(const source &entries, string_view key) -> property_value {
            for (const auto &entry: entries) {
                if (string_view{entry.key.data(), entry.key.size()} == key) {
                    return entry.value;
                }
            }
            return {};
        }

        template <typename Node>
        rain_fn flatten(const Node &node, string_view path) -> void {
            if (node.is_object()) {
                for (const auto &item: node.as_object()) {
                    auto name = path.empty() ? string(item.first) : rainy::core::text::format("{}.{}", path, item.first);
                    flatten(item.second, name);
                }
            } else if (node.is_array()) {
                decltype(node.as_array().size()) index{};
                for (const auto &item: node.as_array()) {
                    flatten(item, rainy::core::text::format("{}[{}]", path, index++));
                }
            } else if (node.is_string()) {
                put(files_, path, node.as_string_view());
            } else if (node.is_bool()) {
                put(files_, path, node.as_bool() ? "true" : "false");
            } else if (node.is_integer()) {
                put(files_, path, rainy::core::text::format("{}", node.as_integer()));
            } else if (node.is_float()) {
                put(files_, path, rainy::core::text::format("{}", node.as_float()));
            }
        }

        static rain_fn read_file(const fs::path &path) -> string {
            rainy::foundation::io::io_context context;
            fs::random_access_file file(context, path);
            const auto size = file.size();
            if (size > 4 * 1024 * 1024) {
                configuration_error("Configuration file exceeds 4 MiB.");
            }
            string result;
            result.resize(static_cast<decltype(result.size())>(size));
            decltype(result.size()) offset{};
            while (offset < result.size()) {
                const auto count = file.read_some_at(offset, {result.data() + offset, result.size() - offset});
                if (!count) {
                    configuration_error("Configuration file read failed.");
                }
                offset += count;
            }
            return result;
        }

        rain_fn resolve_impl(string_view text, unsigned depth) const -> string {
            if (depth >= 16) {
                configuration_error("Circular configuration placeholder.");
            }
            string result;
            while (!text.empty()) {
                const auto start = text.find("${");
                if (start == string_view::npos) {
                    result += text;
                    break;
                }
                result += text.substr(0, start);
                const auto end = text.find('}', start + 2);
                if (end == string_view::npos) {
                    configuration_error("Unclosed configuration placeholder.");
                }
                const auto body = text.substr(start + 2, end - start - 2);
                const auto colon = body.find(':');
                const auto key = body.substr(0, colon);
                if (const auto value = find(key)) {
                    result += resolve_impl(*value, depth + 1);
                } else if (colon != string_view::npos) {
                    result += resolve_impl(body.substr(colon + 1), depth + 1);
                } else {
                    configuration_error("Required configuration placeholder is missing.");
                }
                text = text.substr(end + 1);
            }
            return result;
        }

        source files_;
        source overrides_;
    };
}

#endif
