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
#ifndef CRAZY_WEB_PATH_VARIABLE_HPP
#define CRAZY_WEB_PATH_VARIABLE_HPP

#include <rainy/core/annotations/descriptor.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/charconv.hpp>
#include <rainy/core/text/string.hpp>
#include <rainy/core/text/string_view.hpp>
#include <rainy/core/type_traits.hpp>
#include <rainy/networking/http/request.hpp>

namespace crazy::web {
    namespace http = rainy::networking::http;

    template <typename P>
    concept path_value = rainy::type_traits::type_relations::is_same_v<P, int> ||
                         rainy::type_traits::type_relations::is_same_v<P, rainy::core::text::string> ||
                         rainy::type_traits::type_relations::is_same_v<P, rainy::core::text::string_view>;

    // The MVC consumer supplies a context for the path_variable annotation.
    // The annotation itself owns a structural literal name and is Web-specific.
    struct path_binding_context {
        const http::request &request;
        void *destination;
        bool valid{};
    };

    struct path_variable {
        static constexpr auto target = rainy::annotations::annotation_target::parameter;
        static constexpr bool repeatable = false, metadata_only = false;

        char name[128]{};
        constexpr path_variable() = default; // use the declared parameter name
        template <rainy::annotations::annotation_index N>
        constexpr explicit path_variable(const char (&literal)[N]) {
            static_assert(N <= sizeof(name), "Path variable name is too long.");
            for (rainy::annotations::annotation_index i = 0; i < N; ++i) {
                name[i] = literal[i];
            }
        }

        template <path_value P>
        rain_fn execute(rainy::annotations::annotation_context &ctx) const -> void {
            auto &binding = ctx.as<path_binding_context>();
            auto &result = *static_cast<P *>(binding.destination);
            const auto value = binding.request.path_param(name);
            if (value.empty()) {
                return;
            }
            if constexpr (rainy::type_traits::type_relations::is_same_v<P, int>) {
                const auto conversion = rainy::core::text::from_chars(value.data(), value.data() + value.size(), result);
                binding.valid = conversion && conversion.ptr == value.data() + value.size();
            } else if constexpr (rainy::type_traits::type_relations::is_same_v<P, rainy::core::text::string>) {
                result = rainy::core::text::string(value);
                binding.valid = true;
            } else {
                result = value;
                binding.valid = true;
            }
        }
    };
}

#endif
