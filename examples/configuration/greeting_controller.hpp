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
#ifndef CRAZY_EXAMPLES_CONFIGURATION_GREETING_CONTROLLER_HPP
#define CRAZY_EXAMPLES_CONFIGURATION_GREETING_CONTROLLER_HPP

#include <crazy/web/application.hpp>
#include <crazy/web/mapping.hpp>
#include <rainy/core/memory/shared_ptr.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/string_view.hpp>
#include <rainy/core/type_traits.hpp>

namespace crazy::examples::configuration {

    namespace http = rainy::networking::http;
    namespace config = ::crazy::configuration;
    using namespace rainy::annotations;

    struct greeting_properties {
        RAINY_ANNOTATE_TYPE(greeting_properties, config::configuration_properties("crazy"))
        RAINY_ANNOTATE_FIELD(&greeting_properties::message, config::property("greeting"))
        rainy::core::text::string message{"Hello World!"};
    };

    class greeting_service : public crazy::component<greeting_service, greeting_properties> {
    public:
        explicit greeting_service(rainy::core::memory::shared_ptr<greeting_properties> properties) :
            properties_(rainy::utility::move(properties)) {
        }

        RAINY_NODISCARD rain_fn message() const noexcept -> rainy::core::text::string_view {
            return properties_->message;
        }

    private:
        rainy::core::memory::shared_ptr<greeting_properties> properties_;
    };

    struct endpoint_description {
        static constexpr auto target = rainy::annotations::annotation_target::function;
        static constexpr bool repeatable = false, metadata_only = true;
        rainy::core::text::string_view text;
    };

    class greeting_controller : public crazy::web::controller<greeting_controller> {
    public:
        RAINY_ANNOTATE_MEMBER(&greeting_controller::hello, web::get_mapping("/"), endpoint_description{"Welcome endpoint"})
        RAINY_NODISCARD rain_fn hello() const -> http::response {
            http::response reply{http::http_code::ok};
            reply.content_type("text/plain; charset=utf-8");
            reply.body(service_->message());
            return reply;
        }

        RAINY_ANNOTATE_MEMBER(&greeting_controller::health, web::get_mapping("/health"))
        RAINY_NODISCARD rain_fn health(const http::request &) const -> http::response {
            http::response reply{http::http_code::ok};
            reply.content_type("text/plain; charset=utf-8");
            reply.body(health_status_);
            return reply;
        }

    private:
        RAINY_ANNOTATE_FIELD(&greeting_controller::health_status_, config::value("${crazy.health:UP}"))
        rainy::core::text::string health_status_;
        crazy::auto_wired<greeting_service> service_;
    };

}

#endif
