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
// Standalone C++26 demonstration of the same structural Web annotations.
#include <crazy/web/request_mapping.hpp>
#include <cstdio>
#include <rainy/core/annotations/native_reflection.hpp>

namespace web = crazy::web;
using namespace rainy::annotations;

struct[[= web::request_mapping("/api/users/")]] users_controller {
    [[= web::get_mapping("/")]] void index() {
    }
    [[= web::get_mapping("/{id}")]] int user(int id) {
        return id;
    }
    [[= web::request_mapping("/create", web::request_method::post)]] void create() {
    }
    [[= web::request_mapping("/any")]] void any() {
    }
    [[= web::get_mapping("status")]] void status() {
    }
};

struct[[= web::get_mapping("/readonly")]] readonly_controller {};

const char *method_name(web::request_method method) noexcept {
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

void print_mapping(const char *target, const web::request_mapping &mapping) {
    std::printf("%s method=%s path=%s\n", target, method_name(mapping.method), mapping.path);
}

template <std::meta::info Controller>
bool print_type(const char *target) {
    return native::scan_type<Controller>([&](const auto &mapping, processor_binding) { print_mapping(target, mapping); });
}

template <std::meta::info Member>
bool print_member(const char *target) {
    return native::scan<Member>([&](const auto &mapping, processor_binding) { print_mapping(target, mapping); });
}

int main() {
    if (!print_type<^^users_controller>("users_controller") || !print_member<^^users_controller::index>("index") ||
        !print_member<^^users_controller::user>("user")) {
        return 1;
    }
    constexpr auto parameters = native::parameter_reflections<^^users_controller::user>();
    static_assert(parameters.size() == 1 && std::meta::type_of(parameters[0]) == ^^int);
    constexpr auto name = std::meta::identifier_of(parameters[0]);
    std::printf("parameter %.*s:int\n", static_cast<int>(name.size()), name.data());
    return print_member<^^users_controller::create>("create") && print_member<^^users_controller::any>("any") &&
                   print_member<^^users_controller::status>("status") && print_type<^^readonly_controller>("readonly_controller")
               ? 0
               : 3;
}
