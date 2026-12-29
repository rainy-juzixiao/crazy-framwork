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
#ifndef CRAZY_WEB_REQUEST_MAPPING_HPP
#define CRAZY_WEB_REQUEST_MAPPING_HPP

#include <rainy/core/annotations/descriptor.hpp>

namespace crazy::web {

    enum class request_method {
        any,
        get,
        head,
        post,
        put,
        patch,
        delete_,
        options,
        trace
    };

    // Structural annotation: valid on classes and member functions in both backends.
    struct request_mapping
        : rainy::annotations::annotation<rainy::annotations::annotation_target::type | rainy::annotations::annotation_target::function,
                                         false, true> {
        char path[256]{};
        request_method method{request_method::any};

        template <rainy::annotations::annotation_index N>
        constexpr explicit request_mapping(const char (&literal)[N], request_method verb = request_method::any) : method(verb) {
            static_assert(N <= sizeof(path), "Route literal is too long.");
            for (rainy::annotations::annotation_index i = 0; i < N; ++i) {
                path[i] = literal[i];
            }
        }
    };

    // Fixed-method annotations share the complete mapping contract.
    struct get_mapping : request_mapping {
        template <rainy::annotations::annotation_index N>
        constexpr explicit get_mapping(const char (&literal)[N]) : request_mapping(literal, request_method::get) {
        }
    };

    struct post_mapping : request_mapping {
        template <rainy::annotations::annotation_index N>
        constexpr explicit post_mapping(const char (&literal)[N]) : request_mapping(literal, request_method::post) {
        }
    };

}

#endif
