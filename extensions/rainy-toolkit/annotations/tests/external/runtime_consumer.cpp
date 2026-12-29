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
#include <rainy/core/annotations/runtime_member.hpp>
#include <rainy/core/annotations/runtime_type.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/string.hpp>
#include <rainy/annotations/tests/consumer_annotations.hpp>

using namespace rainy::annotations;
using namespace external_consumer;

struct user_type {
    RAINY_ANNOTATE_MEMBER(&user_type::process, parameter_names("page", "weight"), audit{17}, note{"function"},
                          parameter("page", bounds<int>{3, 9}, note{"page"}), parameter(1, note{"weight"}))
    rain_fn process(int page, double weight) -> void {
    }

    rain_fn invalid(int page) -> void {
    }
    rain_fn owned() -> void {
    }
    rain_fn self(double weight) -> void {
    }
    rain_fn repeatable() -> void {
    }
};

struct class_consumer {
    RAINY_ANNOTATE_TYPE(class_consumer, service_scope{31}, class_note{2}, class_note{3})
    int value{};
};
struct invalid_class {};

// Deliberately nonstructural, runtime-owned payload: C++20's registry stores
// a real Rainy string by value, preserving ownership after a local dies.
struct owned_note {
    static constexpr auto target = rainy::annotations::annotation_target::function;
    static constexpr bool repeatable = false, metadata_only = true;
    rainy::core::text::string text;
};

rain_fn main() -> int {
    auto &registry = runtime_member_registry::instance();
    const auto *meta = registry.find<&user_type::process>();
    if (!meta || meta->argument_types.size() != 2 || !same_runtime_type(meta->argument_types[0], rainy_typeid(int)) ||
        !same_runtime_type(meta->argument_types[1], rainy_typeid(double))) {
        return 1;
    }
    const auto *method_audit = meta->get_annotation<audit>();
    const auto *method_note = meta->get_annotation<note>();
    const auto *page_bounds = meta->get_parameter_annotation<bounds<int>>(0);
    const auto *page_note = meta->get_parameter_annotation<note>(0);
    const auto *weight_note = meta->get_parameter_annotation<note>(1);
    if (!method_audit || method_audit->id != 17 || !method_note || !same_name(method_note->text, "function") || !page_bounds ||
        page_bounds->minimum != 3 || !page_note || !same_name(page_note->text, "page") || !weight_note ||
        !same_name(weight_note->text, "weight") || meta->get_parameter_annotation<bounds<double>>(0)) {
        return 2;
    }

    // Borrowed processor_binding payload addresses remain valid while metadata
    // owns the typed storage.
    processor_binding bindings[5]{};
    if (meta->processors.size() != 5) {
        return 3;
    }
    for (annotation_index i = 0; i < 5; ++i) {
        bindings[i] = meta->processors[i];
    }
    if (!verify_pipeline(bindings, 5)) {
        return 4;
    }

    // Reject an invalid target without inserting a partially registered member.
    if (registry.add<&user_type::invalid>("invalid", audit{17}, parameter(4, bounds<int>{0, 1})) ||
        registry.find<&user_type::invalid>()) {
        return 5;
    }

    if (registry.add<&user_type::invalid>("invalid", parameter(0, audit{17})) ||
        registry.add<&user_type::invalid>("invalid", parameter(0, no_behavior{})) ||
        registry.add<&user_type::invalid>("invalid", unknown{}) ||
        registry.add<&user_type::invalid>("invalid", audit{17}, audit{18}) ||
        registry.add<&user_type::invalid>("invalid", parameter_names("page"), parameter(0, bounds<int>{1, 2}),
                                          parameter("page", bounds<int>{3, 4})) ||
        registry.add<&user_type::self>("self", parameter(0, bounds<int>{1, 2}))) {
        return 8;
    }

    if (!registry.add<&user_type::self>("self", parameter(0, self_parameter{})) ||
        !registry.add<&user_type::repeatable>("repeatable", note{"one"}, note{"two"})) {
        return 9;
    }
    const auto *self = registry.find<&user_type::self>();
    const auto *repeatable = registry.find<&user_type::repeatable>();
    if (!self || self->processors.size() != 1 || !repeatable || repeatable->annotations.size() != 2) {
        return 10;
    }
    context self_context{};
    self->processors[0].execute(&self_context);
    if (self_context.executed != 1 || self_context.minimum != sizeof(double)) {
        return 11;
    }

    {
        owned_note payload{rainy::core::text::string{"owned text"}};
        if (!registry.add<&user_type::owned>("owned", payload)) {
            return 6;
        }
        payload.text = "changed";
    }
    const auto *stored = registry.find<&user_type::owned>();
    if (!stored || !stored->get_annotation<owned_note>() || stored->get_annotation<owned_note>()->text != "owned text") {
        return 7;
    }
    auto &type_registry = runtime_type_registry::instance();
    const auto *class_meta = type_registry.find<class_consumer>();
    if (!class_meta || class_meta->annotations.size() != 3 || !class_meta->get_annotation<service_scope>() ||
        class_meta->get_annotation<service_scope>()->id != 31 || !class_meta->get_annotation<class_note>() ||
        class_meta->get_annotation<audit>()) {
        return 12;
    }
    context type_context{};
    for (const auto &binding: class_meta->processors) {
        if (binding.index != type_target_index) {
            return 13;
        }
        binding.prepare(&type_context);
        binding.execute(&type_context);
    }
    if (type_context.prepared != 1 || type_context.executed != 1 || type_context.audit_id != 31 ||
        type_context.maximum != sizeof(class_consumer)) {
        return 14;
    }
    if (type_registry.add<invalid_class>(audit{17}) || type_registry.add<invalid_class>(parameter(0, self_parameter{})) ||
        type_registry.add<invalid_class>(service_scope{1}, service_scope{2}) || type_registry.find<invalid_class>()) {
        return 15;
    }
    return 0;
}
