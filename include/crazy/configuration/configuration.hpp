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
#ifndef CRAZY_CONFIGURATION_CONFIGURATION_HPP
#define CRAZY_CONFIGURATION_CONFIGURATION_HPP

#include <crazy/configuration/annotations.hpp>
#include <crazy/configuration/environment.hpp>
#include <crazy/extensions/ioc/component.hpp>
#include <crazy/platform.hpp>
#include <crazy/runtime/modules.hpp>
#include <rainy/core/annotations/runtime_field.hpp>
#include <rainy/core/annotations/runtime_type.hpp>
#include <rainy/core/platform.hpp>

namespace crazy::configuration {
    // Registrations retain the actual member pointer and construct a typed binder.
    class binding_registry {
    public:
        CRAZY_RUNTIME_API static rain_fn instance() -> binding_registry &;

        template <auto Field, typename A>
        rain_fn add(string_view name, const A &annotation) -> void {
            using traits = rainy::type_traits::primary_types::member_pointer_traits<decltype(Field)>;
            using owner = typename traits::class_type;
            using field = typename traits::type;
            static_assert(config_scalar<field>, "Unsupported configuration field type.");
            if constexpr (rainy::type_traits::type_relations::is_same_v<A, value>) {
                entries_.emplace_back(binding{rainy_typeid(owner), name, string(annotation.expression), false,
                                              [](environment &env, void *object, string_view expression) {
                                                  static_cast<owner *>(object)->*Field = convert<field>(env.resolve(expression));
                                              }});
            } else {
                entries_.emplace_back(binding{rainy_typeid(owner), name, string(annotation.name), true,
                                              [](environment &env, void *object, string_view key) {
                                                  if (env.find(key)) {
                                                      static_cast<owner *>(object)->*Field = env.get<field>(key);
                                                  }
                                              }});
            }
        }

        rain_fn initialize(extensions::ioc::application_context &context, const rainy::core::typeinfo &type, void *object) const
            -> void {
            for (const auto &entry: entries_) {
                if (!rainy::annotations::same_runtime_type(entry.owner, type)) {
                    continue;
                }
                auto source = context.get_bean<environment>();
                if (!entry.relative) {
                    entry.apply(*source, object, entry.expression);
                    continue;
                }
                const auto *metadata = rainy::annotations::runtime_type_registry::instance().find(type);
                const auto *properties = metadata ? metadata->get_annotation<configuration_properties>() : nullptr;
                if (!properties) {
                    configuration_error("property requires a configuration_properties type annotation.");
                }
                auto key = string_view{entry.expression};
                if (key.empty()) {
                    key = entry.field_name;
                    const auto colon = key.rfind("::");
                    if (colon != string_view::npos) {
                        key = key.substr(colon + 2);
                    }
                }
                auto full = *properties->prefix ? rainy::core::text::format("{}.{}", properties->prefix, key) : string(key);
                entry.apply(*source, object, full);
            }
        }

    private:
        struct binding {
            rainy::core::typeinfo owner;
            string_view field_name;
            string expression;
            bool relative;
            void (*apply)(environment &, void *, string_view);
        };
        rainy::core::collections::vector<binding> entries_;
    };

    inline rain_fn prepare_context(extensions::ioc::application_context &context, environment source) -> void {
        runtime::load_modules(source);
        context.register_bean<environment>();
        *context.get_bean<environment>() = rainy::utility::move(source);
        context.add_bean_initializer(
            [](auto &ctx, const auto &type, void *object) { binding_registry::instance().initialize(ctx, type, object); });
    }
}

namespace rainy::annotations {
    template <>
    struct runtime_type_annotation_processor<::crazy::configuration::configuration_properties> {
        template <typename Type>
        static rain_fn on_register(const ::crazy::configuration::configuration_properties &) -> void {
            ::crazy::extensions::ioc::component_registry::instance().add<Type>();
        }
    };

    template <>
    struct runtime_field_annotation_processor<::crazy::configuration::value> {
        template <auto Field>
        static rain_fn on_register(core::text::string_view name, const ::crazy::configuration::value &annotation) -> void {
            ::crazy::configuration::binding_registry::instance().add<Field>(name, annotation);
        }
    };

    template <>
    struct runtime_field_annotation_processor<::crazy::configuration::property> {
        template <auto Field>
        static rain_fn on_register(core::text::string_view name, const ::crazy::configuration::property &annotation) -> void {
            ::crazy::configuration::binding_registry::instance().add<Field>(name, annotation);
        }
    };
}

#endif
