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
#include <crazy/extensions/ioc/auto_wired.hpp>
#include <crazy/extensions/ioc/component.hpp>
#include <rainy/core/platform.hpp>

using namespace crazy::extensions::ioc;
using rainy::core::exceptions::logic::logic_error;

struct greeting {
    virtual ~greeting() = default;
    virtual rain_fn id() const -> int = 0;
};

struct fast_greeting : component<fast_greeting>, greeting {
    RAINY_ANNOTATE_TYPE(fast_greeting, qualifier("fast"), primary{}, bean_as<greeting>{})
    rain_fn id() const -> int override {
        return 1;
    }
};

struct slow_greeting : component<slow_greeting>, greeting {
    RAINY_ANNOTATE_TYPE(slow_greeting, qualifier("slow"), bean_as<greeting>{})
    rain_fn id() const -> int override {
        return 2;
    }
};

struct absent {};

struct controller : component<controller> {
    auto_wired<greeting> default_greeting;
    auto_wired<greeting> selected{qualifier("slow")};
    auto_wired<greeting> selected_by_name{"fast"};
    auto_wired<absent> optional{optional_bean};
    auto_wired<greeting> missing_qualified{"unknown", optional_bean};
};

struct value_bean {};
struct cycle_b;
struct cycle_a {
    auto_wired<cycle_b> dependency;
};
struct cycle_b {
    auto_wired<cycle_a> dependency;
};
struct required_bean {
    auto_wired<absent> dependency;
};

rain_fn main() -> int {
    application_context context;
    component_registry::instance().register_all(context);
    context.initialize_singletons();
    const auto bean = context.get_bean<controller>();
    if (bean->default_greeting->id() != 1 || bean->selected->id() != 2 || bean->selected_by_name->id() != 1 || bean->optional ||
        bean->missing_qualified) {
        return 1;
    }
    if (bean->default_greeting.get() != static_cast<greeting *>(context.get_bean<fast_greeting>().get()) ||
        bean->selected.get() != static_cast<greeting *>(context.get_bean<slow_greeting>().get())) {
        return 2;
    }

    application_context named;
    named.register_bean<value_bean>({"first", false});
    named.register_bean<value_bean>({"second", true});
    if (named.get_bean<value_bean>().get() != named.get_bean<value_bean>("second").get() ||
        named.get_bean<value_bean>("first").get() == named.get_bean<value_bean>("second").get()) {
        return 3;
    }

    application_context ambiguous;
    ambiguous.register_bean<value_bean>({"one", false});
    ambiguous.register_bean<value_bean>({"two", false});
    try {
        (void) ambiguous.get_bean<value_bean>();
        return 4;
    } catch (const logic_error &) {
    }
    try {
        (void) ambiguous.try_get_bean<value_bean>();
        return 5;
    } catch (const logic_error &) {
    }

    application_context conflicting;
    conflicting.register_bean<value_bean>({"one", true});
    conflicting.register_bean<value_bean>({"two", true});
    try {
        (void) conflicting.get_bean<value_bean>();
        return 6;
    } catch (const logic_error &) {
    }

    application_context cyclic;
    cyclic.register_bean<cycle_a>({"A", false});
    cyclic.register_bean<cycle_b>({"B", false});
    try {
        cyclic.initialize_singletons();
        return 7;
    } catch (const logic_error &error) {
        string_view message{error.what()};
        const auto a = message.find("[A]");
        const auto b = message.find("[B]", a + 1);
        if (a == string_view::npos || b == string_view::npos || message.find("[A]", b + 1) == string_view::npos) {
            return 8;
        }
    }

    application_context required;
    required.register_bean<required_bean>();
    try {
        required.initialize_singletons();
        return 9;
    } catch (const logic_error &) {
    }
    return 0;
}
