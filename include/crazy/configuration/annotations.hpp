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
#ifndef CRAZY_CONFIGURATION_ANNOTATIONS_HPP
#define CRAZY_CONFIGURATION_ANNOTATIONS_HPP

#include <rainy/core/annotations/descriptor.hpp>

namespace crazy::configuration {
    using rainy::annotations::annotation;
    using rainy::annotations::annotation_index;
    using rainy::annotations::annotation_target;

    // Structural values, shared by C++20 markers and the C++26 backend.
    struct configuration_properties : annotation<annotation_target::type, false, true> {
        char prefix[128]{};

        template <annotation_index N>
        constexpr explicit configuration_properties(const char (&name)[N]) {
            static_assert(N <= sizeof(prefix));
            for (annotation_index i = 0; i < N; ++i) {
                prefix[i] = name[i];
            }
        }
    };

    struct value : annotation<annotation_target::field, false, true> {
        char expression[256]{};

        template <annotation_index N>
        constexpr explicit value(const char (&text)[N]) {
            static_assert(N <= sizeof(expression));
            for (annotation_index i = 0; i < N; ++i) {
                expression[i] = text[i];
            }
        }
    };

    struct property : annotation<annotation_target::field, false, true> {
        char name[128]{};
        constexpr property() = default;

        template <annotation_index N>
        constexpr explicit property(const char (&key)[N]) {
            static_assert(N <= sizeof(name));
            for (annotation_index i = 0; i < N; ++i) {
                name[i] = key[i];
            }
        }
    };
}

namespace rainy::annotations {
    template <>
    struct annotation_identity_contract<::crazy::configuration::configuration_properties> {
        static constexpr const char *name = "crazy.configuration.configuration_properties";
        static constexpr unsigned int abi_version = 1;
    };
}

#endif
