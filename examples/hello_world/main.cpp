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

namespace crazy::examples::hello_world {
    namespace http = rainy::networking::http;

    class hello_controller : public web::controller<hello_controller> {
    public:
        RAINY_ANNOTATE_MEMBER(&hello_controller::hello, web::get_mapping("/"))
        rain_fn hello() const -> http::response {
            auto reply = http::response::ok("Hello World!");
            reply.content_type("text/plain; charset=utf-8");
            return reply;
        }
    };
}

rain_fn main(int argc, char **argv) -> int {
    return crazy::web::application::run(argc, argv);
}
