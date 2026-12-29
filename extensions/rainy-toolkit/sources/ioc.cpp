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
#include <crazy/extensions/ioc/component.hpp>

namespace crazy::extensions::ioc {
    rain_fn component_registry::instance() -> component_registry & {
        static component_registry registry;
        return registry;
    }

    rain_fn application_context::active_context() noexcept -> application_context *& {
        static thread_local application_context *context = nullptr;
        return context;
    }
}
