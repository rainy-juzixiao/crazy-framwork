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
#include <examples/annotation_behavior/annotations.hpp>
#include <rainy/core/annotations/runtime_type.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/print.hpp>

using namespace rainy::annotations;
using namespace crazy::examples::annotation_behavior;
using rainy::core::text::println;

struct pager {
    RAINY_ANNOTATE_TYPE(pager, service_scope{7})
    RAINY_ANNOTATE_MEMBER(&pager::list, parameter_names("page"), audit{}, parameter("page", minimum_page{1}))
    rain_fn list(int page) const -> int {
        return page;
    }
};

rain_fn main() -> int {
    const auto *type = runtime_type_registry::instance().find<pager>();
    const auto *member = runtime_member_registry::instance().find<&pager::list>();
    if (!type || type->processors.size() != 1 || !member || member->processors.size() != 2 || member->parameter_names.size() != 1 ||
        member->argument_types.size() != 1 || !same_runtime_type(member->argument_types[0], rainy_typeid(int))) {
        return 1;
    }
    invocation state;
    const auto before = state.page;
    type->processors[0].execute(&state);
    for (const auto &binding: member->processors) {
        binding.prepare(&state);
    }
    for (const auto &binding: member->processors) {
        binding.execute(&state);
    }
    const auto result = pager{}.list(state.page);
    println("service id={}", state.service_id);
    println("parameter {}:int", member->parameter_names[0]);
    println("audit prepared={}", state.prepared ? "true" : "false");
    println("page before={} after={} result={}", before, state.page, result);
    return state.service_id == 7 && state.prepared && result == 1 ? 0 : 2;
}
