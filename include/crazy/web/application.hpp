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
#ifndef CRAZY_WEB_APPLICATION_HPP
#define CRAZY_WEB_APPLICATION_HPP

#include <crazy/configuration/logging.hpp>
#include <crazy/web/controller.hpp>
#include <rainy/core/diagnostics/exceptions.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/charconv.hpp>
#include <rainy/core/text/string_view.hpp>
#include <rainy/logging/logging.hpp>

namespace crazy::web {

    // Application bootstrap: discover annotated components, resolve controllers,
    // register their routes, then serve requests through rainy-toolkit.
    class application {
    public:
        application() = default;

        rain_fn initialize(configuration::environment source = configuration::environment::load_defaults()) -> void {
            configuration::prepare_context(context_, rainy::utility::move(source));
            extensions::ioc::component_registry::instance().register_all(context_);
            auto &controllers = controller_registry::instance();
            if (controllers.empty()) {
                rainy::core::exceptions::throw_exception(
                    rainy::core::exceptions::logic::logic_error{"No annotated web controllers were registered."});
            }
            context_.initialize_singletons();
            controllers.mount_all(context_, server_);
        }

        rain_fn bind(const http::address &endpoint) {
            return server_.bind(endpoint);
        }

        RAINY_NODISCARD rain_fn local_address() const noexcept {
            return server_.local_address();
        }

        rain_fn serve() {
            return server_.serve();
        }

        rain_fn stop() noexcept -> void {
            server_.stop();
        }

        static rain_fn run(int argc = 0, char **argv = nullptr) -> int {
            auto &logging_system = rainy::logging::logging_system::instance();
            const auto log = rainy::logging::get_logger("crazy.web.application");
            http::address endpoint{"127.0.0.1", 8080};
            application app;
            try {
                auto source = configuration::environment::load_defaults();
                for (int i = 1; i < argc; ++i) {
                    rainy::core::text::string_view arg{argv[i]};
                    if (arg.starts_with("--")) {
                        arg = arg.substr(2);
                        const auto equals = arg.find('=');
                        if (equals == rainy::core::text::string_view::npos || equals == 0) {
                            configuration::configuration_error("Expected --key=value.");
                        }
                        source.override_property(arg.substr(0, equals), arg.substr(equals + 1));
                    } else if (i == 1) {
                        source.override_property("server.port", arg);
                    } else {
                        configuration::configuration_error("Unexpected application argument.");
                    }
                }
                try {
                    auto logging_options = configuration::make_logging_options(source);
                    logging_system.configure(logging_options);
                } catch (const rainy::core::exceptions::logic::logic_error &error) {
                    log.error("Failed to configure logging: {}", error.what());
                    logging_system.shutdown();
                    return 1;
                }
                logging_system.start();
                log.debug("Crazy logging configured and started.");
                endpoint.host = source.get<rainy::core::text::string>("server.address", "127.0.0.1");
                endpoint.port = source.get<decltype(endpoint.port)>("server.port", 8080);
                log.debug("Crazy configuration loaded; initializing application.");
                app.initialize(rainy::utility::move(source));
            } catch (const rainy::core::exceptions::logic::logic_error &error) {
                log.error("Crazy startup failed: {}", error.what());
                logging_system.shutdown();
                return 1;
            } catch (...) {
                log.error("Crazy failed to load its configuration.");
                logging_system.shutdown();
                return 1;
            }

            if (auto error = app.bind(endpoint)) {
                log.error("Failed to bind HTTP server: {}", error.value());
                logging_system.shutdown();
                return 1;
            }

            const auto bound = app.local_address();
            log.info("Crazy is listening on http://{}:{}/", bound.host, bound.port);

            if (auto error = app.serve()) {
                log.error("HTTP server stopped with error: {}", error.value());
                logging_system.shutdown();
                return 1;
            }

            logging_system.shutdown();
            return 0;
        }

    private:
        // Destroy the server (and all handlers) before its injected controllers.
        application_context context_;
        http::server server_;
    };

}

#endif
