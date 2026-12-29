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
#include <crazy/crazy.hpp>
#include <rainy/core/layer.hpp>
#include <rainy/core/platform.hpp>

namespace config = crazy::configuration;

struct test_properties {
    RAINY_ANNOTATE_TYPE(test_properties, config::configuration_properties("crazy.test"))
    RAINY_ANNOTATE_FIELD(&test_properties::port, config::property{})
    int port{1};

    RAINY_ANNOTATE_FIELD(&test_properties::enabled, config::property{})
    bool enabled{false};

    RAINY_ANNOTATE_FIELD(&test_properties::title, config::property("name"))
    rainy::core::text::string title;

    RAINY_ANNOTATE_FIELD(&test_properties::rate, config::property{})
    double rate{};

    RAINY_ANNOTATE_FIELD(&test_properties::missing, config::property{})
    int missing{9};
};

struct consumer : crazy::component<consumer, test_properties> {
    explicit consumer(rainy::core::memory::shared_ptr<test_properties> properties) : properties(rainy::utility::move(properties)) {
    }

    RAINY_ANNOTATE_FIELD(&consumer::text, config::value("Hello ${crazy.test.name:Unknown}!"))
    rainy::core::text::string text;

    RAINY_ANNOTATE_FIELD(&consumer::fallback, config::value("${crazy.test.absent:15}"))
    int fallback{};

    rainy::core::memory::shared_ptr<test_properties> properties;
};

struct required_bean {
    RAINY_ANNOTATE_FIELD(&required_bean::missing, config::value("${crazy.test.required-missing}"))
    int missing{};
};

rain_fn main() -> int {
    auto source = config::environment::load_defaults();
    if (source.get<int>("crazy.test.port") != 30) {
        return 1;
    }
    if (source.get<rainy::core::text::string>("crazy.test.name") != "Crazy") {
        return 2;
    }
    if (!rainy::core::layer::set_environment("CRAZY_TEST_PORT", "40")) {
        return 3;
    }
    if (source.get<int>("crazy.test.port") != 40) {
        return 4;
    }
    source.override_property("crazy.test.port", "50");
    if (source.get<int>("crazy.test.port") != 50) {
        return 5;
    }

    crazy::application_context context;
    config::prepare_context(context, rainy::utility::move(source));
    crazy::extensions::ioc::component_registry::instance().register_all(context);
    const auto bean = context.get_bean<consumer>();
    if (bean->text != "Hello Crazy!" || bean->fallback != 15) {
        return 6;
    }
    if (bean->properties->port != 50 || !bean->properties->enabled || bean->properties->title != "Crazy" ||
        bean->properties->rate != 1.25 || bean->properties->missing != 9) {
        return 7;
    }

    context.register_bean<required_bean>();
    try {
        (void) context.get_bean<required_bean>();
        return 8;
    } catch (const rainy::core::exceptions::logic::logic_error &) {
    }
    return 0;
}
