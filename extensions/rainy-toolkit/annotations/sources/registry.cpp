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
#include <rainy/core/annotations/runtime_field.hpp>
#include <rainy/core/annotations/runtime_member.hpp>
#include <rainy/core/annotations/runtime_type.hpp>

namespace rainy::annotations {
    rain_fn runtime_member_registry::instance() -> runtime_member_registry & {
        static runtime_member_registry registry;
        return registry;
    }

    rain_fn runtime_type_registry::instance() -> runtime_type_registry & {
        static runtime_type_registry registry;
        return registry;
    }

    rain_fn runtime_field_registry::instance() -> runtime_field_registry & {
        static runtime_field_registry registry;
        return registry;
    }
}
