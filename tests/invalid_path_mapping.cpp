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
#include <rainy/core/text/print.hpp>
#include <rainy/core/text/string_view.hpp>

namespace {
    using namespace crazy::web;
    using namespace rainy::annotations;
    static_assert(annotation_for<path_variable, int>);
    static_assert(annotation_for<path_variable, rainy::core::text::string_view>);
    static_assert(!annotation_for<path_variable, double>);
    static_assert(!annotation_for<path_variable, void>);

    class broken_controller : public controller<broken_controller> {
    public:
        RAINY_ANNOTATE_MEMBER(&broken_controller::broken, get_mapping("/bad/{id}"), parameter(0, path_variable("other")))
        rain_fn broken(int id) const -> http::response {
            return http::response::ok("unexpected");
        }
    };
}

rain_fn main() -> int {
    crazy::web::application app;
    try {
        app.initialize();
    } catch (const rainy::core::exceptions::logic::logic_error &error) {
        rainy::core::text::string_view message{error.what()};
        if (message.find("Path variable annotation does not match the route.") != decltype(message)::npos) {
            rainy::core::text::println("Path mapping configuration rejected before serving.");
            return 0;
        }
        rainy::core::text::println("Unexpected error: {}", message);
        return 1;
    }
    return 2;
}
