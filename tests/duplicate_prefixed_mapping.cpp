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

namespace {
    using namespace crazy::web;
    class prefixed : public controller<prefixed> {
    public:
        RAINY_ANNOTATE_TYPE(prefixed, request_mapping("/api/"))
        RAINY_ANNOTATE_MEMBER(&prefixed::route, get_mapping("duplicate"))
        rain_fn route() const -> http::response {
            return http::response::ok("first");
        }
    };
    class rooted : public controller<rooted> {
    public:
        RAINY_ANNOTATE_TYPE(rooted, request_mapping("/"))
        RAINY_ANNOTATE_MEMBER(&rooted::route, get_mapping("/api/duplicate"))
        rain_fn route() const -> http::response {
            return http::response::ok("second");
        }
    };
}

rain_fn main() -> int {
    application app;
    try {
        app.initialize();
    } catch (const rainy::core::exceptions::logic::logic_error &error) {
        rainy::core::text::string_view message{error.what()};
        if (message.find("Duplicate HTTP method/path mapping.") != decltype(message)::npos) {
            rainy::core::text::println("Duplicate composed controller paths rejected.");
            return 0;
        }
        rainy::core::text::println("Unexpected error: {}", message);
        return 1;
    }
    return 2;
}
