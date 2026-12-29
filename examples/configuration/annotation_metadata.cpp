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
#include <crazy/configuration/annotations.hpp>
#include <rainy/core/annotations/runtime_field.hpp>
#include <rainy/core/annotations/runtime_type.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/print.hpp>

namespace config = crazy::configuration;
using namespace rainy::annotations;
using rainy::core::text::println;

struct service_properties {
    RAINY_ANNOTATE_TYPE(service_properties, config::configuration_properties("service"))
    RAINY_ANNOTATE_FIELD(&service_properties::port, config::property("port"))
    int port{8080};
    RAINY_ANNOTATE_FIELD(&service_properties::timeout, config::value("${service.timeout:30}"))
    int timeout{30};
};

rain_fn main() -> int {
    const auto *type = runtime_type_registry::instance().find<service_properties>();
    const auto *prefix = type ? type->get_annotation<config::configuration_properties>() : nullptr;
    const config::property *port = nullptr;
    const config::value *timeout = nullptr;
    for (const auto &field: runtime_field_registry::instance().entries()) {
        if (field.identity_key.matches(
                annotation_identity::of<runtime_field_identity<service_properties, &service_properties::port>>())) {
            const auto *entry = field.find_annotation<config::property>();
            port = entry ? entry->value.get_if<config::property>() : nullptr;
        }
        if (field.identity_key.matches(
                annotation_identity::of<runtime_field_identity<service_properties, &service_properties::timeout>>())) {
            const auto *entry = field.find_annotation<config::value>();
            timeout = entry ? entry->value.get_if<config::value>() : nullptr;
        }
    }
    if (!prefix || !port || !timeout) {
        return 1;
    }

    service_properties defaults;
    println("configuration prefix={}", prefix->prefix);
    println("property port name={} default={}", port->name, defaults.port);
    println("value timeout expression={} default={}", timeout->expression, defaults.timeout);
    return 0;
}
