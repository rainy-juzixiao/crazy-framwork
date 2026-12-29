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
#include <rainy/core/platform.hpp>
#include <rainy/core/text/format.hpp>
#include <rainy/foundation/concurrency/thread.hpp>
#include <rainy/networking/http/client.hpp>

namespace {
    using namespace crazy::web;
    using rainy::annotations::parameter;
    using rainy::core::memory::make_shared;
    using rainy::core::text::string;

    struct test_service : crazy::component<test_service> {
        string marker{"IoC"};
    };

    struct test_controller : controller<test_controller> {
        RAINY_ANNOTATE_MEMBER(&test_controller::hello, get_mapping("/intercepted/{name}"), parameter(0, path_variable("name")))
        rain_fn hello(rainy::core::text::string_view name) -> http::response {
            return http::response::ok(name);
        }

        RAINY_ANNOTATE_MEMBER(&test_controller::blocked, get_mapping("/blocked"))
        rain_fn blocked() -> http::response {
            return http::response::ok("not allowed to run");
        }
    };

    struct first_interceptor : interceptor<first_interceptor> {
        rain_fn order() const noexcept -> int override {
            return -10;
        }

        rain_fn matches(const handler_context &context) const -> bool override {
            return context.route == "/intercepted/{name}";
        }

        rain_fn post_handle(handler_context &context) -> void override {
            const auto result = rainy::core::text::format("{}:{}", context.response.body(), service_->marker);
            context.response.body(result);
        }

    private:
        crazy::auto_wired<test_service> service_;
    };

    struct second_interceptor : interceptor<second_interceptor> {
        rain_fn order() const noexcept -> int override {
            return 10;
        }

        rain_fn pre_handle(handler_context &context) -> bool override {
            if (context.route == "/blocked") {
                context.response.status(http::http_code::forbidden).body("blocked");
                return false;
            }
            return true;
        }

        rain_fn post_handle(handler_context &context) -> void override {
            const auto result = rainy::core::text::format("{}:second", context.response.body());
            context.response.body(result);
        }
    };

    struct probe : handler_interceptor {
        probe(string &trace, char name, int priority) : trace(trace), name(name), priority(priority) {
        }

        rain_fn order() const noexcept -> int override {
            return priority;
        }

        rain_fn matches(const handler_context &) const -> bool override {
            return match;
        }

        rain_fn pre_handle(handler_context &) -> bool override {
            record('p');
            if (pre_error) {
                throw 17;
            }
            return allow;
        }

        rain_fn post_handle(handler_context &) -> void override {
            record('o');
            if (post_error) {
                throw 18;
            }
        }

        rain_fn after_completion(handler_context &context) -> void override {
            record(context.failed() ? 'e' : 'a');
            if (context.failed()) {
                try {
                    context.rethrow_failure();
                } catch (int value) {
                    error_seen = value;
                }
            }
            if (completion_error) {
                throw 19;
            }
        }

        rain_fn record(char stage) -> void {
            trace += name;
            trace += stage;
        }

        string &trace;
        char name;
        int priority;
        bool allow{true};
        bool match{true};
        bool pre_error{};
        bool post_error{};
        bool completion_error{};
        int error_seen{};
    };

    rain_fn chain_cases() -> int {
        const auto *metadata = rainy::annotations::runtime_member_registry::instance().find<&test_controller::hello>();
        if (!metadata) {
            return 1;
        }
        http::request request;
        string trace;
        auto a = make_shared<probe>(trace, 'A', 0);
        auto b = make_shared<probe>(trace, 'B', 1);
        interceptor_chain chain;
        chain.add(b);
        chain.add(a);
        const http::server::next_handler next{[&] {
            trace += "H";
            return http::response::ok("hello");
        }};

        auto run = [&] { return chain.invoke(request, *metadata, "/intercepted/{name}", next); };
        if (run().body() != "hello" || trace != "ApBpHBoAoBaAa") {
            return 2;
        }
        trace.clear();
        b->match = false;
        if (run().body() != "hello" || trace != "ApHAoAa") {
            return 3;
        }
        trace.clear();
        b->match = true;
        b->allow = false;
        if (run().status() != http::http_code::forbidden || trace != "ApBpAa") {
            return 4;
        }
        trace.clear();
        b->allow = true;
        b->pre_error = true;
        try {
            run();
            return 5;
        } catch (int value) {
            if (value != 17 || a->error_seen != 17 || trace != "ApBpAe") {
                return 6;
            }
        }
        trace.clear();
        b->pre_error = false;
        b->completion_error = true;
        const http::server::next_handler failing{[&]() -> http::response {
            trace += "H";
            throw 20;
        }};
        try {
            chain.invoke(request, *metadata, "/intercepted/{name}", failing);
            return 7;
        } catch (int value) {
            if (value != 20 || trace != "ApBpHBeAe" || a->error_seen != 20 || b->error_seen != 20) {
                return 8;
            }
        }
        trace.clear();
        b->post_error = true;
        try {
            run();
            return 9;
        } catch (int value) {
            if (value != 18 || trace != "ApBpHBoBeAe") {
                return 10;
            }
        }
        trace.clear();
        b->post_error = false;
        if (run().body() != "hello" || trace != "ApBpHBoAoBaAa") {
            return 11;
        }
        return 0;
    }

    struct running_application {
        application app;
        rainy::foundation::concurrency::thread worker;
        ~running_application() {
            app.stop();
            if (worker.joinable()) {
                worker.join();
            }
        }
    };

    rain_fn http_cases() -> int {
        running_application running;
        running.app.initialize(crazy::configuration::environment{});
        if (auto error = running.app.bind({"127.0.0.1", 0})) {
            return 12;
        }
        const auto address = running.app.local_address();
        running.worker.start([&running] { running.app.serve(); });
        const auto base_url = rainy::core::text::format("http://127.0.0.1:{}", address.port);
        http::client client({base_url.data(), base_url.size()});
        const auto result = client.get("/intercepted/Rainy");
        if (!result || result->status() != http::http_code::ok || result->body() != "Rainy:second:IoC") {
            return 13;
        }
        const auto blocked = client.get("/blocked");
        if (!blocked || blocked->status() != http::http_code::forbidden || blocked->body() != "blocked") {
            return 14;
        }
        const auto unavailable = client.get("/not-mapped");
        if (!unavailable || unavailable->status() != http::http_code::not_found) {
            return 15;
        }
        return 0;
    }
}

rain_fn main() -> int {
    if (const auto error = chain_cases()) {
        return error;
    }
    return http_cases();
}
