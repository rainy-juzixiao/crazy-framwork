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
#include <cstdio>
#include <rainy/core/annotations/native_reflection.hpp>

namespace config = crazy::configuration;
using namespace rainy::annotations;

struct[[= config::configuration_properties("service")]] service_properties {
    [[= config::property("port")]] int port{8080};
    [[= config::value("${service.timeout:30}")]] int timeout{30};
};

int main() {
    service_properties defaults;
    const auto type = native::scan_type<^^service_properties>([&](const config::configuration_properties &value, processor_binding) {
        std::printf("configuration prefix=%s\n", value.prefix);
    });
    const auto port = native::scan_field<^^service_properties::port>([&](const config::property &value, processor_binding) {
        std::printf("property port name=%s default=%d\n", value.name, defaults.port);
    });
    const auto timeout = native::scan_field<^^service_properties::timeout>([&](const config::value &value, processor_binding) {
        std::printf("value timeout expression=%s default=%d\n", value.expression, defaults.timeout);
    });
    return type && port && timeout ? 0 : 1;
}
