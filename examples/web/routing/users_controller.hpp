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
#ifndef CRAZY_EXAMPLES_WEB_ROUTING_USERS_CONTROLLER_HPP
#define CRAZY_EXAMPLES_WEB_ROUTING_USERS_CONTROLLER_HPP

#include <crazy/web/application.hpp>
#include <crazy/web/mapping.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/format.hpp>

namespace crazy::examples::routing {
    using namespace rainy::annotations;
    namespace http = rainy::networking::http;

    class users_controller : public web::controller<users_controller> {
    public:
        RAINY_ANNOTATE_TYPE(users_controller, web::request_mapping("/api/users/"))

        RAINY_ANNOTATE_MEMBER(&users_controller::index, web::get_mapping("/"))
        rain_fn index() const -> http::response {
            return http::response::ok("Users API");
        }

        RAINY_ANNOTATE_MEMBER(&users_controller::user, parameter_names("id"), web::get_mapping("/{id}"),
                              parameter("id", web::path_variable{}))
        rain_fn user(int id) const -> http::response {
            return http::response::ok(rainy::core::text::format("API User {}", id));
        }

        RAINY_ANNOTATE_MEMBER(&users_controller::create, web::request_mapping("/create", web::request_method::post))
        rain_fn create() const -> http::response {
            return http::response::ok("Created");
        }

        RAINY_ANNOTATE_MEMBER(&users_controller::any, web::request_mapping("/any"))
        rain_fn any() const -> http::response {
            return http::response::ok("Any method");
        }

        RAINY_ANNOTATE_MEMBER(&users_controller::status, web::get_mapping("status"))
        rain_fn status() const -> http::response {
            return http::response::ok("API UP");
        }
    };

    // Demonstrate that path variables can also occur in the controller prefix;
    // validation reads the complete composite path rather than the method alone.
    class tenant_controller : public web::controller<tenant_controller> {
    public:
        RAINY_ANNOTATE_TYPE(tenant_controller, web::get_mapping("/tenants/{tenant}/"))

        RAINY_ANNOTATE_MEMBER(&tenant_controller::index, web::request_mapping(""), parameter(0, web::path_variable("tenant")))
        rain_fn index(rainy::core::text::string_view tenant) const -> http::response {
            return http::response::ok(rainy::core::text::format("Tenant {}", tenant));
        }
    };
}

#endif
