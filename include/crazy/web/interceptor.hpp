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
#ifndef CRAZY_WEB_INTERCEPTOR_HPP
#define CRAZY_WEB_INTERCEPTOR_HPP

#include <crazy/crazy.hpp>
#include <crazy/platform.hpp>
#include <exception>
#include <rainy/core/annotations/runtime_member.hpp>
#include <rainy/core/collections/vector.hpp>
#include <rainy/core/memory/shared_ptr.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/string_view.hpp>
#include <rainy/networking/http/server.hpp>

namespace crazy::web {
    namespace http = rainy::networking::http;

    class interceptor_chain;

    class handler_context {
    public:
        handler_context(const http::request &request, const rainy::annotations::runtime_member_metadata &handler,
                        rainy::core::text::string_view route) : request(request), handler(handler), route(route) {
        }

        const http::request &request;
        const rainy::annotations::runtime_member_metadata &handler;
        const rainy::core::text::string_view route;
        http::response response{http::http_code::forbidden};

        RAINY_NODISCARD rain_fn failed() const noexcept -> bool {
            return static_cast<bool>(failure_);
        }

        CRAZY_RUNTIME_API rain_fn rethrow_failure() const -> void;

    private:
        friend class interceptor_chain;
        // Rainy currently has no equivalent of exception_ptr for arbitrary thrown values.
        std::exception_ptr failure_;
    };

    class handler_interceptor {
    public:
        virtual ~handler_interceptor() = default;

        RAINY_NODISCARD virtual rain_fn order() const noexcept -> int {
            return 0;
        }

        RAINY_NODISCARD virtual rain_fn matches(const handler_context &) const -> bool {
            return true;
        }

        virtual rain_fn pre_handle(handler_context &) -> bool {
            return true;
        }

        virtual rain_fn post_handle(handler_context &) -> void {
        }

        virtual rain_fn after_completion(handler_context &) -> void {
        }
    };

    class interceptor_chain {
    public:
        CRAZY_RUNTIME_API rain_fn add(rainy::core::memory::shared_ptr<handler_interceptor> value) -> void;

        RAINY_NODISCARD rain_fn empty() const noexcept -> bool {
            return entries_.empty();
        }

        CRAZY_RUNTIME_API rain_fn invoke(const http::request &request, const rainy::annotations::runtime_member_metadata &handler,
                                         rainy::core::text::string_view route, const http::server::next_handler &next) const
            -> http::response;

    private:
        rainy::core::collections::vector<rainy::core::memory::shared_ptr<handler_interceptor>> entries_;
    };

    class interceptor_registry {
    public:
        CRAZY_RUNTIME_API static rain_fn instance() -> interceptor_registry &;

        template <typename Interceptor>
        rain_fn add() -> void {
            const auto &type = rainy_typeid(Interceptor);
            for (const auto &entry: entries_) {
                if (rainy::annotations::same_runtime_type(entry.type, type)) {
                    return;
                }
            }
            entries_.emplace_back(registration{type, [](application_context &context) {
                                                   rainy::core::memory::shared_ptr<handler_interceptor> result =
                                                       context.get_bean<Interceptor>();
                                                   return result;
                                               }});
        }

        RAINY_NODISCARD CRAZY_RUNTIME_API rain_fn resolve(application_context &context) const
            -> rainy::core::memory::shared_ptr<interceptor_chain>;

    private:
        struct registration {
            rainy::core::typeinfo type;
            rainy::core::memory::shared_ptr<handler_interceptor> (*resolve)(application_context &);
        };
        rainy::core::collections::vector<registration> entries_;
    };

    // Interceptors are managed by the same IoC context as controllers.
    template <typename Derived, typename... Dependencies>
    class interceptor : public handler_interceptor, public crazy::component<Derived, Dependencies...> {
    private:
        struct inject {
            inject() {
                interceptor_registry::instance().add<Derived>();
            }
        };

#if RAINY_USING_MSVC
        virtual rain_fn crazy_touch_interceptor_registration() -> void * {
            return &inject_;
        }
#endif

        inline static inject inject_;
        // Taking the address as a template argument instantiates the registrar
        // even when no object is constructed (including under Clang).
        using registration_anchor = rainy::type_traits::helper::integral_constant<inject *, &inject_>;
    };
}

#endif
