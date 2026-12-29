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
#ifndef RAINY_ANNOTATIONS_TESTS_MARKER_HOST_HPP
#define RAINY_ANNOTATIONS_TESTS_MARKER_HOST_HPP
#include <rainy/core/annotations/runtime_type.hpp>
#include <rainy/core/platform.hpp>

namespace marker_test {
    using namespace rainy::annotations;

    struct method_note : annotation<annotation_target::function, false, true> {};
    struct parameter_note : annotation<annotation_target::parameter, false, true> {};
    struct type_note : annotation<annotation_target::type, false, true> {};

    struct host {
        RAINY_ANNOTATE_TYPE(host, type_note{})
        RAINY_ANNOTATE_MEMBER(&host::first, method_note{})
        rain_fn first() const -> int {
            return value;
        }

        RAINY_ANNOTATE_MEMBER_GROUPED(&host::second, parameter_names("arg"), attach_multi(attach(for_param("arg"), parameter_note{})))
        rain_fn second(int arg) const -> int {
            return value + arg;
        }

        int value;
    };

    static_assert(sizeof(host) == sizeof(int));
    static_assert(alignof(host) == alignof(int));
    static_assert(!rainy::type_traits::properties::is_polymorphic_v<host>);
    static_assert(rainy::type_traits::properties::is_aggregate_v<host>);
    static_assert(rainy::type_traits::properties::is_standard_layout_v<host>);

    template <typename T>
    struct template_host {
        RAINY_ANNOTATE_TYPE(template_host, type_note{})
        RAINY_ANNOTATE_MEMBER(&template_host::method, method_note{})
        rain_fn method() const -> T {
            return value;
        }
        T value;
    };

    // Merely instantiating the specialization, without constructing an object,
    // must retain its registration.
    static_assert(sizeof(template_host<int>) == sizeof(int));
    static_assert(rainy::type_traits::properties::is_aggregate_v<template_host<int>>);

    rain_fn other_translation_unit() -> int;
}

#endif
