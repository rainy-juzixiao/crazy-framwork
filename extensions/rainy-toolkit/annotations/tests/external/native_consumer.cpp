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
#include <rainy/core/annotations/native_reflection.hpp>
#include <rainy/annotations/tests/consumer_annotations.hpp>

using namespace rainy::annotations;
using namespace external_consumer;

[[= audit{17}]][[= note{"function"}]][[= parameter("page", bounds<int>{3, 9}, note{"page"})]][[= parameter(1, note{"weight"})]] void
process(int page, double weight) {
}

[[= audit{17}]][[= parameter(4, bounds<int>{0, 1})]] void invalid(int page) {
}

[[= parameter(0, audit{17})]] void invalid_target(int page) {
}
[[= parameter(0, bounds<int>{1, 2})]] void invalid_type(double page) {
}
[[= parameter(0, no_behavior{})]] void invalid_behavior(int page) {
}
[[= unknown{}]] void invalid_contract() {
}
[[= audit{17}]][[= audit{18}]] void invalid_duplicate() {
}
[[= parameter(0, bounds<int>{1, 2})]][[= parameter("page", bounds<int>{3, 4})]] void invalid_duplicate_parameter(int page) {
}
[[= parameter(0, self_parameter{})]] void self(double weight) {
}
[[= note{"one"}]][[= note{"two"}]] void repeatable() {
}

struct[[= service_scope{31}]][[= class_note{2}]][[= class_note{3}]] class_consumer {
    int value{};
};
struct[[= audit{17}]] invalid_class_target {};
struct[[= parameter(0, self_parameter{})]] invalid_class_attachment {};
struct[[= service_scope{1}]][[= service_scope{2}]] invalid_class_duplicate {};

int main() {
    static_assert(std::meta::type_of(native::parameter_reflections<^^process>()[0]) == ^^int);
    static_assert(std::meta::type_of(native::parameter_reflections<^^process>()[1]) == ^^double);
    processor_binding bindings[5]{};
    annotation_index count{};
    bool valid = native::scan<^^process>([&](const auto &, processor_binding binding) {
        if (count < 5) {
            bindings[count] = binding;
        }
        ++count;
    });
    // Bindings outlive scan because native annotation objects have static
    // constexpr storage. This also proves correct typed dispatch.
    if (!valid || !verify_pipeline(bindings, count)) {
        return 1;
    }

    annotation_index visits{};
    if (native::scan<^^invalid>([&](const auto &, processor_binding) { ++visits; }) || visits != 0) {
        return 2;
    }
    auto reject = [&](const auto &, processor_binding) { ++visits; };
    if (native::scan<^^invalid_target>(reject) || native::scan<^^invalid_type>(reject) || native::scan<^^invalid_behavior>(reject) ||
        native::scan<^^invalid_contract>(reject) || native::scan<^^invalid_duplicate>(reject) ||
        native::scan<^^invalid_duplicate_parameter>(reject) || visits != 0) {
        return 3;
    }
    context self_context{};
    if (!native::scan<^^self>([&](const auto &, processor_binding b) { b.execute(&self_context); }) || self_context.executed != 1 ||
        self_context.minimum != sizeof(double)) {
        return 4;
    }
    int repeated{};
    if (!native::scan<^^repeatable>([&](const auto &, processor_binding) { ++repeated; }) || repeated != 2) {
        return 5;
    }
    context type_context{};
    int type_count{};
    bool correct_target = true;
    if (!native::scan_type<^^class_consumer>([&](const auto &, processor_binding binding) {
            ++type_count;
            if (binding.index != type_target_index) {
                correct_target = false;
            }
            binding.prepare(&type_context);
            binding.execute(&type_context);
        }) ||
        !correct_target || type_count != 3 || type_context.prepared != 1 || type_context.executed != 1 ||
        type_context.audit_id != 31 || type_context.maximum != sizeof(class_consumer)) {
        return 6;
    }
    if (native::scan_type<^^invalid_class_target>(reject) || native::scan_type<^^invalid_class_attachment>(reject) ||
        native::scan_type<^^invalid_class_duplicate>(reject) || visits != 0) {
        return 7;
    }
    return 0;
}
