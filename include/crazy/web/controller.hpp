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
#ifndef CRAZY_WEB_CONTROLLER_HPP
#define CRAZY_WEB_CONTROLLER_HPP

#include <crazy/crazy.hpp>
#include <crazy/platform.hpp>
#include <crazy/web/interceptor.hpp>
#include <crazy/web/path_variable.hpp>
#include <crazy/web/request_mapping.hpp>
#include <rainy/core/annotations/runtime_member.hpp>
#include <rainy/core/annotations/runtime_type.hpp>
#include <rainy/core/collections/vector.hpp>
#include <rainy/core/diagnostics/exceptions.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/string.hpp>
#include <rainy/core/text/string_view.hpp>
#include <rainy/core/type_traits.hpp>
#include <rainy/core/typeinfo.hpp>
#include <rainy/networking/http/server.hpp>

namespace crazy::web {

    namespace http = rainy::networking::http;

    class controller_registry {
    public:
        CRAZY_RUNTIME_API static rain_fn instance() -> controller_registry &;

        template <typename Controller>
        rain_fn add() -> void {
            const auto &type = rainy_typeid(Controller);
            for (const auto &entry: controllers_) {
                if (rainy::annotations::same_runtime_type(entry.type, type)) {
                    return;
                }
            }

            controllers_.emplace_back(
                controller_registration{type, [](application_context &context) { (void) context.get_bean<Controller>(); }});
        }

        template <typename Controller>
        rain_fn add_base_mapping(const request_mapping &mapping) -> void {
            base_mappings_.emplace_back(base_mapping_registration{rainy_typeid(Controller), mapping});
        }

        template <auto Handler>
        rain_fn add_mapping(request_method method, rainy::core::text::string_view path) -> void {
            using traits = rainy::annotations::runtime_member_traits<Handler>;
            using controller_type = typename traits::owner_type;
            using argument_list = typename traits::argument_list;

            static_assert(rainy::type_traits::type_relations::is_same_v<typename traits::return_type, http::response>,
                          "HTTP mappings currently return rainy::networking::http::response.");

            mappings_.emplace_back(mapping_registration{
                rainy_typeid(controller_type), method, rainy::core::text::string(path),
                [](application_context &context, http::server &server, rainy::core::text::string_view verb,
                   rainy::core::text::string_view route, const chain_pointer &chain) {
                    auto bindings = create_bindings<Handler>(route, argument_list{});
                    auto bean = context.get_bean<controller_type>();
                    const auto *metadata = rainy::annotations::runtime_member_registry::instance().find<Handler>();
                    server.route(verb, route,
                                 [bean = rainy::utility::move(bean), bindings = rainy::utility::move(bindings), chain, metadata,
                                  pattern = rainy::core::text::string(route)](const http::request &request) {
                                     if (chain->empty()) {
                                         return invoke_bound<Handler>(*bean, request, bindings, 0, argument_list{});
                                     }
                                     return chain->invoke(
                                         request, *metadata, {pattern.data(), pattern.size()}, http::server::next_handler{[&] {
                                             return invoke_bound<Handler>(*bean, request, bindings, 0, argument_list{});
                                         }});
                                 });
                }});
        }

        RAINY_NODISCARD rain_fn empty() const noexcept -> bool {
            return controllers_.empty();
        }

        rain_fn mount_all(application_context &context, http::server &server) const -> void {
            const auto resolved = resolve_mappings();

            for (const auto &entry: controllers_) {
                entry.resolve(context);
            }

            const auto chain = interceptor_registry::instance().resolve(context);
            for (const auto &entry: resolved) {
                entry.mapping->mount(context, server, method_name(entry.method), {entry.path.data(), entry.path.size()}, chain);
            }
        }

    private:
        using chain_pointer = rainy::core::memory::shared_ptr<interceptor_chain>;
        using index_type = rainy::annotations::annotation_index;
        using path_bindings = rainy::core::collections::vector<path_variable>;
        using string_view = rainy::core::text::string_view;

        rain_fn read_base_mapping(const rainy::core::typeinfo &type) const -> const request_mapping * {
            const request_mapping *mapping = nullptr;
            for (const auto &entry: base_mappings_) {
                if (!rainy::annotations::same_runtime_type(entry.controller, type)) {
                    continue;
                }
                if (mapping) {
                    throw_logic_error("Duplicate controller request mapping.");
                }
                mapping = &entry.mapping;
            }
            return mapping;
        }

        static constexpr rain_fn method_name(request_method method) -> const char * {
            switch (method) {
                case request_method::get:
                    return "GET";
                case request_method::head:
                    return "HEAD";
                case request_method::post:
                    return "POST";
                case request_method::put:
                    return "PUT";
                case request_method::patch:
                    return "PATCH";
                case request_method::delete_:
                    return "DELETE";
                case request_method::options:
                    return "OPTIONS";
                case request_method::trace:
                    return "TRACE";
                default:
                    return "";
            }
        }

        // Controller roots are canonical: a relative/leading-slash method is
        // appended with exactly one separator. A method "/" or "" maps the base
        // itself. A non-root method retains its own trailing-slash semantics.
        static rain_fn compose_path(string_view base, string_view method) -> rainy::core::text::string {
            if (!base.empty() && base.front() != '/') {
                throw_logic_error("Controller base path must begin with /.");
            }
            while (!base.empty() && base.back() == '/') {
                base = base.substr(0, base.size() - 1);
            }
            while (!method.empty() && method.front() == '/') {
                method = method.substr(1);
            }
            rainy::core::text::string full(base);
            if (full.empty() || !method.empty()) {
                full += "/";
            }
            if (!method.empty()) {
                full += method;
            }
            return full;
        }

        // Read route parameter names using the same full-segment {name} syntax
        // as Rainy's router. Never implement request matching in Crazy.
        static rain_fn route_variables(string_view route) {
            rainy::core::collections::vector<string_view> names;
            while (!route.empty()) {
                const auto slash = route.find('/');
                const auto segment = route.substr(0, slash);
                if (segment.size() > 2 && segment.front() == '{' && segment.back() == '}') {
                    const auto name = segment.substr(1, segment.size() - 2);
                    if (name.find('{') != string_view::npos || name.find('}') != string_view::npos) {
                        throw_logic_error("Invalid HTTP path variable name.");
                    }
                    for (const auto prior: names) {
                        if (prior == name) {
                            throw_logic_error("Duplicate HTTP path variable name.");
                        }
                    }
                    names.emplace_back(name);
                } else if (segment.find('{') != string_view::npos || segment.find('}') != string_view::npos) {
                    throw_logic_error("HTTP path variable must occupy a complete segment.");
                }
                if (slash == string_view::npos) {
                    break;
                }
                route = route.substr(slash + 1);
            }
            return names;
        }

        template <auto Handler, typename... Args>
        static rain_fn create_bindings(string_view route, rainy::type_traits::other_trans::type_list<Args...>) -> path_bindings {
            const auto *metadata = rainy::annotations::runtime_member_registry::instance().find<Handler>();
            if (!metadata) {
                throw_logic_error("Missing HTTP handler annotation metadata.");
            }
            const auto names = route_variables(route);
            path_bindings bindings;
            index_type index{};
            auto bind = [&]<typename P>() {
                const auto *variable = metadata->template get_parameter_annotation<path_variable>(index);
                if constexpr (rainy::type_traits::type_relations::is_same_v<P, const http::request &>) {
                    if (variable) {
                        throw_logic_error("HTTP request argument cannot be a path variable.");
                    }
                    bindings.emplace_back(path_variable{});
                } else if constexpr (path_value<P>) {
                    if (!variable) {
                        throw_logic_error("HTTP argument requires a path_variable annotation.");
                    }
                    auto resolved = *variable;
                    if (resolved.name[0] == '\0') {
                        if (index >= metadata->parameter_names.size()) {
                            throw_logic_error("Unnamed path_variable requires a declared parameter name.");
                        }
                        const auto name = metadata->parameter_names[index];
                        if (name.empty() || name.size() >= sizeof(resolved.name)) {
                            throw_logic_error("Invalid declared path variable name.");
                        }
                        for (index_type i = 0; i < name.size(); ++i) {
                            resolved.name[i] = name[i];
                        }
                        resolved.name[name.size()] = '\0';
                    }
                    bool found = false;
                    for (const auto name: names) {
                        if (name == resolved.name) {
                            found = true;
                        }
                    }
                    if (!found) {
                        throw_logic_error("Path variable annotation does not match the route.");
                    }
                    for (const auto &previous: bindings) {
                        if (previous.name[0] && string_view(previous.name) == resolved.name) {
                            throw_logic_error("Path variable is bound to multiple handler arguments.");
                        }
                    }
                    bindings.emplace_back(resolved);
                } else {
                    throw_logic_error("Unsupported HTTP handler argument type.");
                }
                ++index;
            };
            (bind.template operator()<Args>(), ...);
            for (const auto name: names) {
                bool found = false;
                for (const auto &binding: bindings) {
                    if (name == binding.name) {
                        found = true;
                    }
                }
                if (!found) {
                    throw_logic_error("HTTP route has an unbound path variable.");
                }
            }
            return bindings;
        }

        template <auto Handler, typename Controller, typename... Values>
        static rain_fn invoke_bound(Controller &bean, const http::request &, const path_bindings &, index_type,
                                    rainy::type_traits::other_trans::type_list<>, Values &&...values) -> http::response {
            return rainy::utility::invoke(Handler, bean, rainy::utility::forward<Values>(values)...);
        }

        // Each recursion frame owns the converted argument until invocation
        // returns, avoiding an untyped tuple or dynamically typed invocation.
        template <auto Handler, typename Controller, typename P, typename... Args, typename... Values>
        static rain_fn invoke_bound(Controller &bean, const http::request &request, const path_bindings &bindings, index_type i,
                                    rainy::type_traits::other_trans::type_list<P, Args...>, Values &&...values) -> http::response {
            using remaining = rainy::type_traits::other_trans::type_list<Args...>;
            if constexpr (rainy::type_traits::type_relations::is_same_v<P, const http::request &>) {
                return invoke_bound<Handler>(bean, request, bindings, i + 1, remaining{}, rainy::utility::forward<Values>(values)...,
                                             request);
            } else if constexpr (path_value<P>) {
                P converted{};
                path_binding_context context{request, &converted};
                rainy::annotations::processor_binding binding{i, &bindings[i], rainy::annotations::processor_for<path_variable, P>()};
                binding.execute(&context);
                if (!context.valid) {
                    http::response reply{http::http_code::bad_request};
                    reply.body("Invalid path variable");
                    return reply;
                }
                return invoke_bound<Handler>(bean, request, bindings, i + 1, remaining{}, rainy::utility::forward<Values>(values)...,
                                             rainy::utility::move(converted));
            } else {
                return http::response{http::http_code::bad_request};
            }
        }

        struct controller_registration {
            rainy::core::typeinfo type;
            void (*resolve)(application_context &);
        };

        struct base_mapping_registration {
            rainy::core::typeinfo controller;
            request_mapping mapping;
        };

        struct mapping_registration {
            rainy::core::typeinfo controller;
            request_method method;
            rainy::core::text::string path;
            void (*mount)(application_context &, http::server &, rainy::core::text::string_view, rainy::core::text::string_view,
                          const chain_pointer &);
        };

        RAINY_NORETURN static rain_fn throw_logic_error(const char *message) -> void {
            rainy::core::exceptions::throw_exception(rainy::core::exceptions::logic::logic_error{message});
        }

        struct resolved_mapping {
            const mapping_registration *mapping;
            rainy::core::text::string path;
            request_method method;
        };

        rain_fn resolve_mappings() const -> rainy::core::collections::vector<resolved_mapping> {
            rainy::core::collections::vector<resolved_mapping> resolved;
            // Controllers and member annotations can initialize in either order.
            // Combine and validate only after both registries are complete.
            for (const auto &mapping: mappings_) {
                const controller_registration *owner = nullptr;
                for (const auto &controller: controllers_) {
                    if (rainy::annotations::same_runtime_type(mapping.controller, controller.type)) {
                        owner = &controller;
                        break;
                    }
                }
                if (!owner) {
                    throw_logic_error("HTTP mapping refers to an unregistered controller.");
                }
                const auto *base = read_base_mapping(owner->type);
                auto path = compose_path(base ? string_view{base->path} : string_view{}, {mapping.path.data(), mapping.path.size()});
                auto method = mapping.method;
                if (base && base->method != request_method::any) {
                    if (method != request_method::any && method != base->method) {
                        throw_logic_error("HTTP method conflicts with controller request mapping.");
                    }
                    method = base->method;
                }
                auto append = [&](request_method verb) {
                    if (!*method_name(verb)) {
                        throw_logic_error("Invalid HTTP request method.");
                    }
                    for (const auto &previous: resolved) {
                        if (previous.method == verb && previous.path == path) {
                            throw_logic_error("Duplicate HTTP method/path mapping.");
                        }
                    }
                    resolved.emplace_back(resolved_mapping{&mapping, path, verb});
                };
                if (method == request_method::any) {
                    constexpr request_method verbs[]{request_method::get,     request_method::head,  request_method::post,
                                                     request_method::put,     request_method::patch, request_method::delete_,
                                                     request_method::options, request_method::trace};
                    for (auto verb: verbs) {
                        append(verb);
                    }
                } else {
                    append(method);
                }
            }
            return resolved;
        }

        rainy::core::collections::vector<controller_registration> controllers_;
        rainy::core::collections::vector<mapping_registration> mappings_;
        rainy::core::collections::vector<base_mapping_registration> base_mappings_;
    };

    // A controller is a component. Typed HTTP annotations are consumed by the
    // web module through the independent Rainy runtime annotation registry.
    template <typename Derived, typename... Dependencies>
    class controller : public crazy::component<Derived, Dependencies...> {
    private:
        struct inject {
            inject() {
                controller_registry::instance().add<Derived>();
            }
        };

#if RAINY_USING_MSVC
        virtual rain_fn crazy_touch_controller_registration() -> void * {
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

    // Derived mapping annotations inherit the same registration behavior.
    template <typename Mapping>
        requires rainy::type_traits::type_relations::is_base_of_v<::crazy::web::request_mapping, Mapping>
    struct runtime_annotation_processor<Mapping> {
        template <auto Member>
        static rain_fn on_register(const Mapping &mapping) -> void {
            ::crazy::web::controller_registry::instance().add_mapping<Member>(mapping.method, mapping.path);
        }
    };

    template <typename Mapping>
        requires rainy::type_traits::type_relations::is_base_of_v<::crazy::web::request_mapping, Mapping>
    struct runtime_type_annotation_processor<Mapping> {
        template <typename Controller>
        static rain_fn on_register(const Mapping &mapping) -> void {
            ::crazy::web::controller_registry::instance().add_base_mapping<Controller>(mapping);
        }
    };

}

#endif
