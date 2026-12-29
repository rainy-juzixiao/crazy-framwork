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
#include <crazy/runtime/modules.hpp>
#include <crazy/web/application.hpp>
#include <crazy/web/interceptor.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/format.hpp>
#include <rainy/core/text/print.hpp>
#include <rainy/foundation/concurrency/thread.hpp>
#include <rainy/foundation/os/module_context.hpp>
#include <rainy/networking/http/client.hpp>

namespace {
    namespace http = rainy::networking::http;
    struct running_application {
        crazy::web::application app;
        rainy::foundation::concurrency::thread worker;

        ~running_application() {
            app.stop();
            if (worker.joinable()) {
                worker.join();
            }
        }
    };
}

rain_fn main() -> int {
    using crazy::configuration::environment;
    environment disabled;
    disabled.load_yaml("crazy:\n  modules:\n    enabled: false\n    directory: ignored\n");
    crazy::runtime::load_modules(disabled);
    if (!crazy::web::controller_registry::instance().empty()) {
        return 1;
    }

    environment source;
    source.load_yaml("crazy:\n  modules:\n    enabled: true\n  dummy: 0\ngreeting:\n  message: Dynamic greeting\n");
    source.override_property("crazy.modules.directory", CRAZY_TEST_MODULE_DIR);
    running_application running;
    running.app.initialize(source);
    if (crazy::web::controller_registry::instance().empty()) {
        return 2;
    }

    rainy::foundation::dynamic_library::module_context plugin(CRAZY_TEST_MODULE_PATH, false);
    using address_function = const void *(unsigned int);
    address_function *remote_address = nullptr;
    if (!plugin.load_symbol_to("crazy_module_registry_address", remote_address)) {
        rainy::core::text::println("Cannot query loaded module registries.");
        return 3;
    }
    const void *addresses[]{&rainy::annotations::runtime_member_registry::instance(),
                            &rainy::annotations::runtime_type_registry::instance(),
                            &rainy::annotations::runtime_field_registry::instance(),
                            &crazy::extensions::ioc::component_registry::instance(),
                            &crazy::configuration::binding_registry::instance(),
                            &crazy::web::controller_registry::instance(),
                            &crazy::web::interceptor_registry::instance(),
                            &rainy::logging::logging_system::instance()};
    for (unsigned int i = 0; i < 8; ++i) {
        if (remote_address(i) != addresses[i]) {
            rainy::core::text::println("Registry {} differs between host and module.", i);
            return 4;
        }
    }
    const auto local_identity = rainy::annotations::annotation_identity::of<crazy::configuration::configuration_properties>();
    auto foreign_identity = local_identity;
    foreign_identity.local_key = remote_address(8);
    if (!foreign_identity.local_key || foreign_identity.local_key == local_identity.local_key ||
        !local_identity.matches(foreign_identity)) {
        rainy::core::text::println("Explicit contract must match a different local token in a hidden module.");
        return 7;
    }
    ++foreign_identity.abi_version;
    if (local_identity.matches(foreign_identity)) {
        return 8;
    }
    foreign_identity.local_key = local_identity.local_key;
    if (local_identity.matches(foreign_identity)) {
        return 9;
    }
    // Loading the same directory again must be idempotent, with no duplicate route.
    crazy::runtime::load_modules(source);
    if (running.app.bind({"127.0.0.1", 0})) {
        return 5;
    }
    const auto port = running.app.local_address().port;
    running.worker.start([&running] { running.app.serve(); });
    const auto base_url = rainy::core::text::format("http://127.0.0.1:{}", port);
    http::client client({base_url.data(), base_url.size()});
    const auto reply = client.get("/module/Rainy");
    if (!reply || reply->status() != http::http_code::ok || reply->body() != "Dynamic greeting, Rainy!") {
        rainy::core::text::println("Dynamic module did not execute the injected greeting.");
        return 6;
    }
    rainy::core::text::println("Eight shared registries, stable annotation contract, dynamic route, configuration and IoC verified.");
    return 0;
}
