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
#ifndef RAINY_CORE_ANNOTATIONS_IMPLEMENTS_MARKER_HPP
#define RAINY_CORE_ANNOTATIONS_IMPLEMENTS_MARKER_HPP

// Keep registration storage and its function inside a named nested type.
// The enclosing class acquires neither a data member nor a virtual method.
// A separate function body permits the annotated member to be declared below
// the macro, while the inline static initializer runs once across TUs.
// An address ODR-use in static_assert also instantiates the initializer for
// an instantiated class template, without adding another host declaration.
#define RAINY_IMPLEMENTS_ANNOTATION_MARKER(name, ...)                                                                                     \
    struct name {                                                                                                                     \
        static bool register_annotation() {                                                                                           \
            return __VA_ARGS__;                                                                                                       \
        }                                                                                                                             \
        inline static const bool registered = register_annotation();                                                                  \
    };                                                                                                                                \
    static_assert(&name::registered != nullptr);

#endif
