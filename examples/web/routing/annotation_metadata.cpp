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
#include <crazy/web/request_mapping.hpp>
#include <rainy/core/annotations/runtime_type.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/print.hpp>

namespace web = crazy::web;
using namespace rainy::annotations;
using rainy::core::text::println;

struct users_controller {
    RAINY_ANNOTATE_TYPE(users_controller, web::request_mapping("/api/users/"))

    RAINY_ANNOTATE_MEMBER(&users_controller::index, web::get_mapping("/"))
    rain_fn index() -> void {
    }

    RAINY_ANNOTATE_MEMBER(&users_controller::user, parameter_names("id"), web::get_mapping("/{id}"))
    rain_fn user(int id) -> int {
        return id;
    }

    RAINY_ANNOTATE_MEMBER(&users_controller::create, web::request_mapping("/create", web::request_method::post))
    rain_fn create() -> void {
    }

    RAINY_ANNOTATE_MEMBER(&users_controller::any, web::request_mapping("/any"))
    rain_fn any() -> void {
    }

    RAINY_ANNOTATE_MEMBER(&users_controller::status, web::get_mapping("status"))
    rain_fn status() -> void {
    }
};

struct readonly_controller {
    RAINY_ANNOTATE_TYPE(readonly_controller, web::get_mapping("/readonly"))
};

rain_fn method_name(web::request_method method) noexcept -> const char * {
    switch (method) {
        case web::request_method::any:
            return "ANY";
        case web::request_method::get:
            return "GET";
        case web::request_method::post:
            return "POST";
        default:
            return "OTHER";
    }
}

rain_fn print_mapping(const char *target, const web::request_mapping *mapping) -> bool {
    if (!mapping) {
        return false;
    }
    println("{} method={} path={}", target, method_name(mapping->method), mapping->path);
    return true;
}

template <typename Controller, typename Mapping>
rain_fn print_type(const char *target) -> bool {
    const auto *metadata = runtime_type_registry::instance().find<Controller>();
    return print_mapping(target, metadata ? metadata->template get_annotation<Mapping>() : nullptr);
}

template <auto Member, typename Mapping>
rain_fn print_member(const char *target) -> bool {
    const auto *metadata = runtime_member_registry::instance().find<Member>();
    return print_mapping(target, metadata ? metadata->template get_annotation<Mapping>() : nullptr);
}

rain_fn main() -> int {
    if (!print_type<users_controller, web::request_mapping>("users_controller") ||
        !print_member<&users_controller::index, web::get_mapping>("index") ||
        !print_member<&users_controller::user, web::get_mapping>("user")) {
        return 1;
    }
    const auto *user = runtime_member_registry::instance().find<&users_controller::user>();
    if (!user || user->parameter_names.size() != 1 || user->argument_types.size() != 1 ||
        !same_runtime_type(user->argument_types[0], rainy_typeid(int))) {
        return 2;
    }
    println("parameter {}:int", user->parameter_names[0]);
    return print_member<&users_controller::create, web::request_mapping>("create") &&
                   print_member<&users_controller::any, web::request_mapping>("any") &&
                   print_member<&users_controller::status, web::get_mapping>("status") &&
                   print_type<readonly_controller, web::get_mapping>("readonly_controller")
               ? 0
               : 3;
}
