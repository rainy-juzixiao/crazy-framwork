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
#include <rainy/annotations/tests/marker_host.hpp>
#include <rainy/core/platform.hpp>

rain_fn main() -> int {
    using namespace marker_test;
    // Check registration before constructing a host.
    const auto &registry = runtime_member_registry::instance();
    if (registry.entries().size() != 3) {
        return 1;
    }
    const auto *first = registry.find<&host::first>();
    const auto *second = registry.find<&host::second>();
    const auto *type = runtime_type_registry::instance().find<host>();
    if (!first || !first->get_annotation<method_note>()) {
        return 2;
    }
    if (!second || !second->get_parameter_annotation<parameter_note>(0)) {
        return 3;
    }
    if (!type || !type->get_annotation<type_note>()) {
        return 4;
    }
    const auto *generic_member = registry.find<&template_host<int>::method>();
    const auto *generic_type = runtime_type_registry::instance().find<template_host<int>>();
    if (!generic_member || !generic_member->get_annotation<method_note>() || !generic_type ||
        !generic_type->get_annotation<type_note>()) {
        return 7;
    }
    if (other_translation_unit() != sizeof(int)) {
        return 5;
    }
    // The old virtual touch made the host non-aggregate. The new marker
    // leaves the sole non-static data member directly decomposable.
    auto [value] = host{42};
    return value == 42 ? 0 : 6;
}
