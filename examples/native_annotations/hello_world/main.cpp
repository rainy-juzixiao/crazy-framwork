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
#include <crazy/web/mapping.hpp>
#include <rainy/core/annotations/native_reflection.hpp>
#include <rainy/core/diagnostics/exceptions.hpp>
#include <rainy/core/platform.hpp>

namespace crazy::examples::native_hello_world {
    namespace http = rainy::networking::http;
    using namespace rainy::annotations;

    class hello_controller : public web::controller<hello_controller> {
    public:
        [[= web::get_mapping("/")]] rain_fn hello() const -> http::response {
            auto reply = http::response::ok("Hello World!");
            reply.content_type("text/plain; charset=utf-8");
            return reply;
        }
    };

    // Explicitly import this native annotation into the existing Web registry.
    // This example does not automatically discover native controllers or methods.
    const bool native_registration = [] {
        if (!native::scan<^^hello_controller::hello>([](const web::get_mapping &mapping, processor_binding) {
                runtime_member_registry::instance().add_required<&hello_controller::hello>("&hello_controller::hello", mapping);
            })) {
            rainy::core::exceptions::throw_exception(
                rainy::core::exceptions::logic::logic_error{"Invalid native Hello World annotation."});
        }
        return true;
    }();
}

rain_fn main(int argc, char **argv) -> int {
    return crazy::web::application::run(argc, argv);
}
