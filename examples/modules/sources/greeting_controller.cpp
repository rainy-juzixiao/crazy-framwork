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

namespace crazy::examples::modules {
    namespace http = rainy::networking::http;
    namespace config = ::crazy::configuration;
    using namespace rainy::annotations;

    struct module_properties {
        RAINY_ANNOTATE_TYPE(module_properties, config::configuration_properties("greeting"))
        RAINY_ANNOTATE_FIELD(&module_properties::message, config::property("message"))
        rainy::core::text::string message{"Hello from module"};
    };

    class greeting_service : public crazy::component<greeting_service, module_properties> {
    public:
        explicit greeting_service(rainy::core::memory::shared_ptr<module_properties> properties) :
            properties_(rainy::utility::move(properties)) {
        }

        RAINY_NODISCARD rain_fn message() const -> rainy::core::text::string_view {
            return properties_->message;
        }

    private:
        rainy::core::memory::shared_ptr<module_properties> properties_;
    };

    class greeting_controller : public crazy::web::controller<greeting_controller> {
    public:
        RAINY_ANNOTATE_MEMBER(&greeting_controller::hello, web::get_mapping("/module/{name}"),
                              parameter(0, web::path_variable("name")))
        rain_fn hello(rainy::core::text::string_view name) const -> http::response {
            const auto text = rainy::core::text::format("{}, {}!", service_->message(), name);
            auto response = http::response::ok(text);
            response.content_type("text/plain; charset=utf-8");
            return response;
        }

    private:
        crazy::auto_wired<greeting_service> service_;
    };
}
