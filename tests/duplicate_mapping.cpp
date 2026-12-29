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
#include <rainy/core/diagnostics/exceptions.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/print.hpp>
#include <rainy/core/text/string_view.hpp>

namespace {

    class duplicate_controller : public crazy::web::controller<duplicate_controller> {
    public:
        RAINY_ANNOTATE_MEMBER(&duplicate_controller::first, crazy::web::get_mapping{"/duplicate"})
        rain_fn first() const -> rainy::networking::http::response {
            return rainy::networking::http::response::ok("first");
        }

        RAINY_ANNOTATE_MEMBER(&duplicate_controller::second, crazy::web::get_mapping{"/duplicate"})
        rain_fn second() const -> rainy::networking::http::response {
            return rainy::networking::http::response::ok("second");
        }
    };

}

rain_fn main() -> int {
    crazy::web::application app;
    try {
        app.initialize();
    } catch (const rainy::core::exceptions::logic::logic_error &error) {
        const rainy::core::text::string_view message{error.what()};
        if (message.find("Duplicate HTTP method/path mapping.") != decltype(message)::npos) {
            rainy::core::text::println("Duplicate mapping rejected.");
            return 0;
        }
        rainy::core::text::println("Unexpected startup error: {}", message);
        return 1;
    }

    rainy::core::text::println("Duplicate mapping was not rejected.");
    return 1;
}
