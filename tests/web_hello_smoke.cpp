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
#include <examples/configuration/greeting_controller.hpp>
#include <examples/web/routing/path_variables_controller.hpp>
#include <examples/web/routing/users_controller.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/format.hpp>
#include <rainy/core/text/print.hpp>
#include <rainy/foundation/concurrency/thread.hpp>
#include <rainy/networking/http/client.hpp>

namespace {

    using namespace crazy::examples::configuration;
    using namespace crazy::examples::routing;

    // The test uses an actual Rainy HTTP server and client on a temporary
    // loopback port. Stop and join the server even if a check fails.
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
    // Both Web and ordinary metadata inhabit the independent Rainy registry.
    const auto *metadata = rainy::annotations::runtime_member_registry::instance().find<&greeting_controller::hello>();
    if (!metadata || !metadata->argument_types.empty() || !metadata->get_annotation<crazy::web::get_mapping>() ||
        !metadata->get_annotation<endpoint_description>() ||
        metadata->get_annotation<endpoint_description>()->text != "Welcome endpoint") {
        rainy::core::text::println("Typed Web annotation metadata not discovered.");
        return 1;
    }

    running_application running;
    running.app.initialize();

    if (auto error = running.app.bind({"127.0.0.1", 0})) {
        rainy::core::text::println("Failed to bind test HTTP server: {}", error.value());
        return 1;
    }

    const auto port = running.app.local_address().port;
    if (!port) {
        rainy::core::text::println("The test server did not receive a port.");
        return 1;
    }

    running.worker.start([&running] { running.app.serve(); });

    const auto base_url = rainy::core::text::format("http://127.0.0.1:{}", port);
    http::client client({base_url.data(), base_url.size()});
    const auto result = client.get("/");
    if (!result || result->status() != http::http_code::ok || result->body() != "Hello World!") {
        rainy::core::text::println("GET / did not return HTTP 200 and Hello World!");
        return 1;
    }

    rainy::core::text::println("GET /: HTTP 200 {}", result->body());

    const auto health = client.get("/health");
    if (!health || health->status() != http::http_code::ok || health->body() != "UP") {
        rainy::core::text::println("GET /health did not return HTTP 200 and UP");
        return 1;
    }
    rainy::core::text::println("GET /health: HTTP 200 {}", health->body());

    const auto user = client.get("/users/42");
    if (!user || user->status() != http::http_code::ok || user->body() != "User 42") {
        return 2;
    }
    rainy::core::text::println("GET /users/42: HTTP 200 {}", user->body());

    const auto greeting = client.get("/greet/Rainy/7");
    if (!greeting || greeting->status() != http::http_code::ok || greeting->body() != "Rainy #7") {
        return 3;
    }
    rainy::core::text::println("GET /greet/Rainy/7: HTTP 200 {}", greeting->body());

    const auto echo = client.get("/echo/Crazy");
    if (!echo || echo->status() != http::http_code::ok || echo->body() != "Crazy") {
        return 6;
    }

    const auto api_root = client.get("/api/users");
    if (!api_root || api_root->status() != http::http_code::ok || api_root->body() != "Users API") {
        return 7;
    }
    rainy::core::text::println("GET /api/users: HTTP 200 {}", api_root->body());
    const auto api_user = client.get("/api/users/42");
    if (!api_user || api_user->status() != http::http_code::ok || api_user->body() != "API User 42") {
        return 8;
    }
    rainy::core::text::println("GET /api/users/42: HTTP 200 {}", api_user->body());
    const auto api_status = client.get("/api/users/status");
    if (!api_status || api_status->status() != http::http_code::ok || api_status->body() != "API UP") {
        return 9;
    }
    const auto created = client.post("/api/users/create", "");
    if (!created || created->status() != http::http_code::ok || created->body() != "Created") {
        return 11;
    }
    const auto any_get = client.get("/api/users/any");
    const auto any_post = client.post("/api/users/any", "");
    if (!any_get || !any_post || any_get->body() != "Any method" || any_post->body() != "Any method") {
        return 12;
    }

    const auto tenant = client.get("/tenants/Rainy");
    if (!tenant || tenant->status() != http::http_code::ok || tenant->body() != "Tenant Rainy") {
        return 10;
    }
    rainy::core::text::println("GET /tenants/Rainy: HTTP 200 {}", tenant->body());
    const auto tenant_post = client.post("/tenants/Rainy", "");
    if (!tenant_post || tenant_post->status() != http::http_code::method_not_allowed) {
        return 13;
    }

    const char *invalid_paths[]{"/users/nope", "/users/12x", "/users/999999999999999999999", "/api/users/nope"};
    for (const auto path: invalid_paths) {
        const auto bad = client.get(path);
        if (!bad || bad->status() != http::http_code::bad_request) {
            return 4;
        }
        rainy::core::text::println("GET {}: HTTP 400", path);
    }

    const char *missing_paths[]{"/users",  "/users/",     "/users/42/extra",     "/unknown", "/42",
                                "/status", "/api/users/", "/api/users/42/extra", "/tenants/"};
    for (const auto path: missing_paths) {
        const auto missing = client.get(path);
        if (!missing || missing->status() != http::http_code::not_found) {
            return 5;
        }
        rainy::core::text::println("GET {}: HTTP 404", path);
    }

    const auto wrong_method = client.post("/", "ignored");
    if (!wrong_method || wrong_method->status() != http::http_code::method_not_allowed) {
        rainy::core::text::println("POST / did not return HTTP 405");
        return 1;
    }
    rainy::core::text::println("POST /: HTTP 405");
    return 0;
}
