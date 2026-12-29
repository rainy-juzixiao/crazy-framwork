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
#include <rainy/core/platform.hpp>

using namespace crazy::extensions::ioc;

struct service {
    int value = 42;
};

struct consumer {
    auto_wired<service> first;
    auto_wired<service> second;
};

struct cycle_b;
struct cycle_a {
    auto_wired<cycle_b> other;
};
struct cycle_b {
    auto_wired<cycle_a> other;
};

rain_fn main() -> int {
    using rainy::core::exceptions::logic::logic_error;
    application_context first;
    first.register_bean<service>();
    first.register_bean<consumer>();
    const auto a = first.get_bean<consumer>();

    if (!a->first || a->first.has_inject_failed() || a->first.get() != first.get_bean<service>().get() ||
        a->first.get() != a->second.get() || (*a->first).value != 42) {
        return 1;
    }

    application_context second;
    second.register_bean<service>();
    second.register_bean<consumer>();
    const auto b = second.get_bean<consumer>();
    if (a->first.get() == b->first.get()) {
        return 2;
    }

    auto_wired<service> explicitly_wired{first};
    if (explicitly_wired.get() != a->first.get()) {
        return 3;
    }

    try {
        auto_wired<service> outside_context;
        return 4;
    } catch (const logic_error &) {
    }

    application_context missing;
    missing.register_bean<consumer>();
    try {
        (void) missing.get_bean<consumer>();
        return 5;
    } catch (const logic_error &) {
    }
    missing.register_bean<service>();
    if (!missing.get_bean<consumer>()->first) {
        return 6;
    }

    first.register_bean<cycle_a>();
    first.register_bean<cycle_b>();
    try {
        (void) first.get_bean<cycle_a>();
        return 7;
    } catch (const logic_error &) {
    }

    try {
        auto_wired<service> outside_context;
        return 8;
    } catch (const logic_error &) {
    }
    return 0;
}
