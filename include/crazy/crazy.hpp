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
#ifndef CRAZY_CRAZY_HPP
#define CRAZY_CRAZY_HPP

#include <crazy/configuration/configuration.hpp>
#include <crazy/configuration/logging.hpp>
#include <crazy/extensions/rainy_toolkit.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/type_traits.hpp>
#include <rainy/logging/logging.hpp>

namespace crazy {

    using application_context = extensions::ioc::application_context;
    using extensions::ioc::bean_as;
    using extensions::ioc::bean_options;
    using extensions::ioc::optional_bean;
    using extensions::ioc::primary;
    using extensions::ioc::qualifier;

    template <typename T>
    using auto_wired = extensions::ioc::auto_wired<T>;

    template <typename Derived, typename... Dependencies>
    using component = extensions::ioc::component<Derived, Dependencies...>;

    // Non-web application bootstrap; Web applications use web::application.
    class application {
    public:
        template <typename Runner, typename Configure>
        static rain_fn run(Configure &&configure) -> int {
            auto &logging_system = rainy::logging::logging_system::instance();
            const auto log = rainy::logging::get_logger("crazy.application");
            try {
                auto source = configuration::environment::load_defaults();
                try {
                    auto logging_options = configuration::make_logging_options(source);
                    logging_system.configure(logging_options);
                } catch (const rainy::core::exceptions::logic::logic_error &error) {
                    log.error("Failed to configure logging: {}", error.what());
                    logging_system.shutdown();
                    return 1;
                }
                logging_system.start();
                log.debug("Non-Web application logging is started.");
                application_context context;
                configuration::prepare_context(context, rainy::utility::move(source));
                extensions::ioc::component_registry::instance().register_all(context);
                rainy::utility::invoke(rainy::utility::forward<Configure>(configure), context);
                context.initialize_singletons();
                context.get_bean<Runner>()->run();
            } catch (const rainy::core::exceptions::logic::logic_error &error) {
                log.error("Crazy startup failed: {}", error.what());
                logging_system.shutdown();
                return 1;
            } catch (...) {
                log.error("Crazy failed to load its configuration.");
                logging_system.shutdown();
                return 1;
            }
            logging_system.shutdown();
            return 0;
        }
    };

}

#endif
