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
#ifndef CRAZY_EXTENSIONS_IOC_COMPONENT_HPP
#define CRAZY_EXTENSIONS_IOC_COMPONENT_HPP

#include <crazy/extensions/ioc/application_context.hpp>
#include <crazy/extensions/ioc/bean_annotations.hpp>
#include <crazy/extensions/ioc/platform.hpp>
#include <rainy/core/annotations/runtime_type.hpp>
#include <rainy/core/collections/vector.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/typeinfo.hpp>

namespace crazy::extensions::ioc {

    class component_registry {
    public:
        CRAZY_IOC_API static rain_fn instance() -> component_registry &;

        template <typename Component, typename... Dependencies>
        rain_fn add() -> void {
            const auto &type = rainy_typeid(Component);
            for (const auto &entry: entries_) {
                if (entry.type.hash_code() == type.hash_code() && entry.type.name() == type.name()) {
                    return;
                }
            }

            entries_.emplace_back(registration{
                type, [](application_context &context) { context.register_bean<Component, Dependencies...>(options<Component>()); }});
        }

        template <typename Interface, typename Component>
        rain_fn add_binding() -> void {
            const auto &interface_type = rainy_typeid(Interface);
            const auto &component = rainy_typeid(Component);
            for (const auto &entry: bindings_) {
                if (rainy::annotations::same_runtime_type(entry.interface_type, interface_type) &&
                    rainy::annotations::same_runtime_type(entry.component, component)) {
                    return;
                }
            }
            bindings_.emplace_back(binding_registration{interface_type, component, [](application_context &context) {
                                                            auto info = options<Component>();
                                                            context.register_binding<Interface, Component>(info, info.name);
                                                        }});
        }

        rain_fn register_all(application_context &context) const -> void {
            // Register every definition before any controller is resolved.
            // This makes static registration order irrelevant.
            for (const auto &entry: entries_) {
                entry.register_bean(context);
            }
            for (const auto &entry: bindings_) {
                entry.register_bean(context);
            }
        }

    private:
        template <typename Component>
        static rain_fn options() -> bean_options {
            bean_options result{rainy_typeid(Component).name(), false};
            const auto *metadata = rainy::annotations::runtime_type_registry::instance().find<Component>();
            if (metadata) {
                if (const auto *name = metadata->template get_annotation<qualifier>()) {
                    result.name = name->name;
                }
                result.primary = metadata->template get_annotation<primary>() != nullptr;
            }
            return result;
        }

        struct binding_registration {
            rainy::core::typeinfo interface_type;
            rainy::core::typeinfo component;
            void (*register_bean)(application_context &);
        };

        struct registration {
            rainy::core::typeinfo type;
            void (*register_bean)(application_context &);
        };

        rainy::core::collections::vector<registration> entries_;
        rainy::core::collections::vector<binding_registration> bindings_;
    };

    // Intrusive CRTP annotation. Mirrors the registration mechanism of
    // rainy::core::enable_for_type_convert in rainy/core/typeinfo.hpp.
    template <typename Derived, typename... Dependencies>
    class component {
    public:
        virtual ~component() = default;

    private:
        struct inject {
            inject() {
                component_registry::instance().add<Derived, Dependencies...>();
            }
        };

#if RAINY_USING_MSVC
        // The virtual member ODR-uses the registrar when MSVC instantiates
        // the base specialization, even if the derived class is never named
        // by the application's entry point.
        virtual rain_fn crazy_touch_component_registration() -> void * {
            return &inject_;
        }
#endif

        inline static inject inject_;
        // Taking the address as a template argument instantiates the registrar
        // even when no object is constructed (including under Clang).
        using registration_anchor = rainy::type_traits::helper::integral_constant<inject *, &inject_>;
    };

}
namespace rainy::annotations {
    template <typename Interface>
    struct runtime_type_annotation_processor<::crazy::extensions::ioc::bean_as<Interface>> {
        template <typename Component>
        static rain_fn on_register(const ::crazy::extensions::ioc::bean_as<Interface> &) -> void {
            ::crazy::extensions::ioc::component_registry::instance().add_binding<Interface, Component>();
        }
    };
}

#endif
