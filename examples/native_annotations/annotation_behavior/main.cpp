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
#include <cstdio>
#include <examples/annotation_behavior/annotations.hpp>
#include <rainy/core/annotations/native_reflection.hpp>

using namespace rainy::annotations;
using namespace crazy::examples::annotation_behavior;

struct[[= service_scope{7}]] pager {
    [[= audit{}]][[= parameter("page", minimum_page{1})]] int list(int page) const {
        return page;
    }
};

int main() {
    constexpr auto parameters = native::parameter_reflections<^^pager::list>();
    static_assert(parameters.size() == 1 && std::meta::type_of(parameters[0]) == ^^int);
    constexpr auto name = std::meta::identifier_of(parameters[0]);

    invocation state;
    const auto before = state.page;
    if (!native::scan_type<^^pager>([&](const service_scope &, processor_binding binding) { binding.execute(&state); })) {
        return 1;
    }

    processor_binding bindings[2]{};
    annotation_index count{};
    if (!native::scan<^^pager::list>([&](const auto &, processor_binding binding) {
            if (count < 2) {
                bindings[count] = binding;
            }
            ++count;
        }) ||
        count != 2) {
        return 2;
    }
    for (const auto &binding: bindings) {
        binding.prepare(&state);
    }
    for (const auto &binding: bindings) {
        binding.execute(&state);
    }

    // The consumer runs its own pipeline; metadata discovery does not invoke a handler.
    const auto result = pager{}.list(state.page);
    std::printf("service id=%d\n", state.service_id);
    std::printf("parameter %.*s:int\n", static_cast<int>(name.size()), name.data());
    std::printf("audit prepared=%s\n", state.prepared ? "true" : "false");
    std::printf("page before=%d after=%d result=%d\n", before, state.page, result);
    return state.service_id == 7 && state.prepared && result == 1 ? 0 : 3;
}
