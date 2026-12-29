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
#include <crazy/web/application.hpp>
#include <crazy/web/interceptor.hpp>
#include <rainy/core/annotations/runtime_field.hpp>
#include <rainy/core/annotations/runtime_type.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/logging/logging.hpp>

#if RAINY_USING_WINDOWS
#define CRAZY_MODULE_TEST_API __declspec(dllexport)
#else
#define CRAZY_MODULE_TEST_API __attribute__((visibility("default")))
#endif

// Diagnostic export only in the test build; normal modules need no entrypoint.
extern "C" CRAZY_MODULE_TEST_API rain_fn crazy_module_registry_address(unsigned int index) -> const void * {
    switch (index) {
        case 0:
            return &rainy::annotations::runtime_member_registry::instance();
        case 1:
            return &rainy::annotations::runtime_type_registry::instance();
        case 2:
            return &rainy::annotations::runtime_field_registry::instance();
        case 3:
            return &crazy::extensions::ioc::component_registry::instance();
        case 4:
            return &crazy::configuration::binding_registry::instance();
        case 5:
            return &crazy::web::controller_registry::instance();
        case 6:
            return &crazy::web::interceptor_registry::instance();
        case 7:
            return &rainy::logging::logging_system::instance();
        case 8:
            return rainy::annotations::annotation_identity::of<crazy::configuration::configuration_properties>().local_key;
        default:
            return nullptr;
    }
}
