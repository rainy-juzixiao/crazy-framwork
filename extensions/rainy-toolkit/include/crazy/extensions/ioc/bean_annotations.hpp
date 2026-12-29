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
#ifndef CRAZY_EXTENSIONS_IOC_BEAN_ANNOTATIONS_HPP
#define CRAZY_EXTENSIONS_IOC_BEAN_ANNOTATIONS_HPP

#include <rainy/core/annotations/descriptor.hpp>

namespace crazy::extensions::ioc {
    struct qualifier : rainy::annotations::annotation<rainy::annotations::annotation_target::type, false, true> {
        char name[128]{};

        template <rainy::annotations::annotation_index N>
        constexpr explicit qualifier(const char (&literal)[N]) {
            static_assert(N <= sizeof(name), "Bean qualifier is too long.");
            for (rainy::annotations::annotation_index i = 0; i < N; ++i) {
                name[i] = literal[i];
            }
        }
    };

    struct primary : rainy::annotations::annotation<rainy::annotations::annotation_target::type, false, true> {};

    template <typename Interface>
    struct bean_as : rainy::annotations::annotation<rainy::annotations::annotation_target::type, false, true> {};
}

#endif
