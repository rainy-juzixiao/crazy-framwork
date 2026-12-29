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
#ifndef CRAZY_EXAMPLES_WEB_ROUTING_PATH_VARIABLES_CONTROLLER_HPP
#define CRAZY_EXAMPLES_WEB_ROUTING_PATH_VARIABLES_CONTROLLER_HPP

#include <crazy/web/application.hpp>
#include <crazy/web/mapping.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/format.hpp>
#include <rainy/core/text/string_view.hpp>

namespace crazy::examples::routing {
    namespace http = rainy::networking::http;
    using namespace rainy::annotations;

    class path_variables_controller : public web::controller<path_variables_controller> {
    public:
        RAINY_ANNOTATE_MEMBER(&path_variables_controller::user, parameter_names("id"), web::get_mapping("/users/{id}"),
                              parameter("id", web::path_variable{}))
        RAINY_NODISCARD rain_fn user(int id) const -> http::response {
            return http::response::ok(rainy::core::text::format("User {}", id));
        }

        RAINY_ANNOTATE_MEMBER(&path_variables_controller::greet, web::get_mapping("/greet/{name}/{id}"),
                              parameter(0, web::path_variable("name")), parameter(1, web::path_variable("id")))
        RAINY_NODISCARD rain_fn greet(rainy::core::text::string name, int id) const -> http::response {
            return http::response::ok(rainy::core::text::format("{} #{}", name, id));
        }

        RAINY_ANNOTATE_MEMBER(&path_variables_controller::echo, web::get_mapping("/echo/{text}"),
                              parameter(0, web::path_variable("text")))
        RAINY_NODISCARD rain_fn echo(rainy::core::text::string_view text) const -> http::response {
            return http::response::ok(text);
        }
    };
}

#endif
