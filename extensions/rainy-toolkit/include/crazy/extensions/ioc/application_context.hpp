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
#ifndef CRAZY_EXTENSIONS_IOC_APPLICATION_CONTEXT_HPP
#define CRAZY_EXTENSIONS_IOC_APPLICATION_CONTEXT_HPP

#include <crazy/extensions/ioc/platform.hpp>
#include <rainy/core/collections/vector.hpp>
#include <rainy/core/diagnostics/exceptions.hpp>
#include <rainy/core/functional/delegate.hpp>
#include <rainy/core/memory/shared_ptr.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/format.hpp>
#include <rainy/core/text/string.hpp>
#include <rainy/core/text/string_view.hpp>
#include <rainy/core/type_traits.hpp>
#include <rainy/core/typeinfo.hpp>

namespace crazy::extensions::ioc {
    using rainy::core::text::string;
    using rainy::core::text::string_view;

    struct bean_options {
        string_view name{};
        bool primary{false};
    };

    // Every application context owns its singleton bean definitions and resolution stack.
    class application_context {
    public:
        using bean_initializer = void (*)(application_context &, const rainy::core::typeinfo &, void *);

        RAINY_NODISCARD static rain_fn current() -> application_context & {
            if (!active_context()) {
                throw_logic_error("auto_wired requires an active application_context.");
            }
            return *active_context();
        }

        rain_fn add_bean_initializer(bean_initializer initializer) -> void {
            initializers_.emplace_back(initializer);
        }

        template <typename T, typename... Dependencies>
            requires rainy::type_traits::properties::is_constructible_v<T, rainy::core::memory::shared_ptr<Dependencies>...>
        rain_fn register_bean(bean_options options = {}) -> void {
            add_definition<T>(
                options,
                [](application_context &context) { return rainy::core::memory::make_shared<T>(context.get_bean<Dependencies>()...); },
                true);
        }

        // An interface candidate refers to its already registered concrete bean.
        // Both lookups therefore share the same object and lifecycle.
        template <typename Interface, typename Implementation>
            requires rainy::type_traits::type_relations::is_base_of_v<Interface, Implementation>
        rain_fn register_binding(bean_options options = {}, string_view implementation_name = {}) -> void {
            add_definition<Interface>(
                options,
                [name = string(implementation_name)](application_context &context) {
                    rainy::core::memory::shared_ptr<Interface> result =
                        context.get_bean<Implementation>(string_view{name.data(), name.size()});
                    return result;
                },
                false);
        }

        template <typename T>
        RAINY_NODISCARD rain_fn get_bean(string_view qualifier = {}) -> rainy::core::memory::shared_ptr<T> {
            return resolve<T>(select<T>(qualifier, true));
        }

        template <typename T>
        RAINY_NODISCARD rain_fn try_get_bean(string_view qualifier = {}) -> rainy::core::memory::shared_ptr<T> {
            const auto definition = select<T>(qualifier, false);
            return definition ? resolve<T>(definition) : rainy::core::memory::shared_ptr<T>{};
        }

        rain_fn initialize_singletons() -> void {
            for (decltype(beans_.size()) i = 0; i < beans_.size(); ++i) {
                auto definition = beans_[i];
                definition->initialize(*this);
            }
        }

    private:
        CRAZY_IOC_API static rain_fn active_context() noexcept -> application_context *&;

        RAINY_NORETURN static rain_fn throw_logic_error(const char *message) -> void {
            rainy::core::exceptions::throw_exception(rainy::core::exceptions::logic::logic_error{message});
        }

        static rain_fn same_type(const rainy::core::typeinfo &left, const rainy::core::typeinfo &right) noexcept -> bool {
            return left.hash_code() == right.hash_code() && left.name() == right.name();
        }

        struct bean_definition_base {
            bean_definition_base(const rainy::core::typeinfo &type, bean_options options, bool initialize_fields) :
                type(type), name(options.name), primary(options.primary), initialize_fields(initialize_fields) {
            }
            virtual ~bean_definition_base() = default;
            virtual rain_fn initialize(application_context &) -> void = 0;

            rainy::core::typeinfo type;
            string name;
            bool primary;
            bool initialize_fields;
            bool creating{false};

            RAINY_NODISCARD rain_fn label() const -> string {
                return name.empty() ? string(type.name()) : rainy::core::text::format("{}[{}]", type.name(), name);
            }
        };

        template <typename T>
        struct bean_definition final : bean_definition_base {
            using factory_type = rainy::functional::delegate<rainy::core::memory::shared_ptr<T>(application_context &)>;

            bean_definition(bean_options options, factory_type factory, bool initialize_fields) :
                bean_definition_base(rainy_typeid(T), options, initialize_fields), factory(rainy::utility::move(factory)) {
            }

            rain_fn initialize(application_context &context) -> void override {
                (void) context.create_instance(*this);
            }

            factory_type factory;
            rainy::core::memory::shared_ptr<T> instance;
        };

        using definition_ptr = rainy::core::memory::shared_ptr<bean_definition_base>;

        class creation_scope {
        public:
            creation_scope(application_context &context, bean_definition_base &definition) :
                context_(context), previous_(active_context()) {
                context_.resolving_.emplace_back(&definition);
                active_context() = &context;
            }
            ~creation_scope() {
                active_context() = previous_;
                context_.resolving_.pop_back();
            }
            creation_scope(const creation_scope &) = delete;
            creation_scope &operator=(const creation_scope &) = delete;

        private:
            application_context &context_;
            application_context *previous_;
        };

        template <typename T, typename Factory>
        rain_fn add_definition(bean_options options, Factory &&factory, bool initialize_fields) -> void {
            for (const auto &entry: beans_) {
                if (same_type(entry->type, rainy_typeid(T)) && string_view{entry->name.data(), entry->name.size()} == options.name) {
                    throw_logic_error("Bean is already registered with this type and name.");
                }
            }
            definition_ptr definition = rainy::core::memory::make_shared<bean_definition<T>>(
                options, rainy::utility::forward<Factory>(factory), initialize_fields);
            beans_.emplace_back(rainy::utility::move(definition));
        }

        template <typename T>
        rain_fn select(string_view qualifier, bool required) const -> definition_ptr {
            definition_ptr candidate, primary;
            decltype(beans_.size()) count{}, primary_count{};
            for (const auto &entry: beans_) {
                if (!same_type(entry->type, rainy_typeid(T))) {
                    continue;
                }
                if (!qualifier.empty() && string_view{entry->name.data(), entry->name.size()} != qualifier) {
                    continue;
                }
                candidate = entry;
                ++count;
                if (entry->primary) {
                    primary = entry;
                    ++primary_count;
                }
            }
            if (count == 0) {
                if (!required) {
                    return {};
                }
                const auto message =
                    rainy::core::text::format("No matching bean of type {} (qualifier: {}).", rainy_typeid(T).name(), qualifier);
                throw_logic_error(message.c_str());
            }
            if (count == 1) {
                return candidate;
            }
            if (primary_count == 1) {
                return primary;
            }
            const auto message = rainy::core::text::format("Ambiguous bean of type {}: {} candidates ({} primary).",
                                                           rainy_typeid(T).name(), count, primary_count);
            throw_logic_error(message.c_str());
        }

        template <typename T>
        rain_fn resolve(const definition_ptr &definition) -> rainy::core::memory::shared_ptr<T> {
            return create_instance(*static_cast<bean_definition<T> *>(definition.get()));
        }

        template <typename T>
        rain_fn create_instance(bean_definition<T> &definition) -> rainy::core::memory::shared_ptr<T> {
            if (definition.creating) {
                throw_cycle(definition);
            }
            if (!definition.instance) {
                definition.creating = true;
                try {
                    creation_scope scope{*this, definition};
                    auto instance = definition.factory(*this);
                    if (definition.initialize_fields) {
                        for (auto initialize: initializers_) {
                            initialize(*this, rainy_typeid(T), instance.get());
                        }
                    }
                    definition.instance = rainy::utility::move(instance);
                } catch (...) {
                    definition.creating = false;
                    throw;
                }
                definition.creating = false;
            }
            return definition.instance;
        }

        RAINY_NORETURN rain_fn throw_cycle(const bean_definition_base &definition) const -> void {
            string message{"Circular bean dependency: "};
            bool in_cycle = false;
            for (const auto *entry: resolving_) {
                if (entry == &definition) {
                    in_cycle = true;
                }
                if (in_cycle) {
                    message += entry->label();
                    message += " -> ";
                }
            }
            message += definition.label();
            throw_logic_error(message.c_str());
        }

        rainy::core::collections::vector<definition_ptr> beans_;
        rainy::core::collections::vector<bean_initializer> initializers_;
        rainy::core::collections::vector<bean_definition_base *> resolving_;
    };
}

#endif
