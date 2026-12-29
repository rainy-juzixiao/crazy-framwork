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
#ifndef CRAZY_EXTENSIONS_IOC_AUTO_WIRED_HPP
#define CRAZY_EXTENSIONS_IOC_AUTO_WIRED_HPP

#include <crazy/extensions/ioc/application_context.hpp>
#include <crazy/extensions/ioc/bean_annotations.hpp>
#include <rainy/core/platform.hpp>

namespace crazy::extensions::ioc {
    struct optional_bean_t {};
    inline constexpr optional_bean_t optional_bean{};

    template <typename T>
    class auto_wired {
    public:
        using element_type = T;

        auto_wired() : auto_wired(application_context::current()) {
        }
        explicit auto_wired(string_view name) : auto_wired(application_context::current(), name) {
        }
        explicit auto_wired(qualifier selector) : auto_wired(string_view{selector.name}) {
        }
        explicit auto_wired(optional_bean_t) : auto_wired(application_context::current(), {}, optional_bean) {
        }
        auto_wired(string_view name, optional_bean_t) : auto_wired(application_context::current(), name, optional_bean) {
        }
        auto_wired(qualifier selector, optional_bean_t) : auto_wired(string_view{selector.name}, optional_bean) {
        }

        explicit auto_wired(application_context &context, string_view name = {}) : object_(context.get_bean<T>(name)) {
        }
        auto_wired(application_context &context, string_view name, optional_bean_t) : object_(context.try_get_bean<T>(name)) {
        }

        RAINY_NODISCARD rain_fn get() const noexcept -> T * {
            return object_.get();
        }
        RAINY_NODISCARD rain_fn operator->() const noexcept -> T * {
            return get();
        }
        RAINY_NODISCARD rain_fn operator*() const noexcept -> T & {
            return *get();
        }
        RAINY_NODISCARD explicit operator bool() const noexcept {
            return get() != nullptr;
        }
        RAINY_NODISCARD rain_fn has_inject_failed() const noexcept -> bool {
            return !*this;
        }

    private:
        rainy::core::memory::shared_ptr<T> object_;
    };
}

#endif
