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
#include <crazy/web/interceptor.hpp>
#include <rainy/core/platform.hpp>

namespace crazy::web {
    rain_fn handler_context::rethrow_failure() const -> void {
        if (failure_) {
            std::rethrow_exception(failure_);
        }
    }

    rain_fn interceptor_chain::add(rainy::core::memory::shared_ptr<handler_interceptor> value) -> void {
        if (!value) {
            rainy::core::exceptions::throw_exception(rainy::core::exceptions::logic::logic_error{"Null HTTP interceptor."});
        }
        entries_.emplace_back(rainy::utility::move(value));
        // Stable registration order for equal priorities.
        for (auto i = entries_.size() - 1; i > 0 && entries_[i]->order() < entries_[i - 1]->order(); --i) {
            auto previous = rainy::utility::move(entries_[i - 1]);
            entries_[i - 1] = rainy::utility::move(entries_[i]);
            entries_[i] = rainy::utility::move(previous);
        }
    }

    rain_fn interceptor_chain::invoke(const http::request &request, const rainy::annotations::runtime_member_metadata &handler,
                                      rainy::core::text::string_view route, const http::server::next_handler &next) const
        -> http::response {
        if (empty()) {
            return next();
        }

        handler_context context{request, handler, route};
        rainy::core::collections::vector<handler_interceptor *> active;
        active.reserve(entries_.size());

        const auto complete = [&] {
            for (auto i = active.size(); i > 0; --i) {
                try {
                    active[i - 1]->after_completion(context);
                } catch (...) {
                    // Completion callbacks must not prevent the other callbacks or
                    // replace the original failure. Report via logging when available.
                }
            }
        };

        try {
            bool proceed = true;
            for (const auto &entry: entries_) {
                if (!entry->matches(context)) {
                    continue;
                }
                if (!entry->pre_handle(context)) {
                    proceed = false;
                    break;
                }
                active.emplace_back(entry.get());
            }

            if (proceed) {
                context.response = next();
                for (auto i = active.size(); i > 0; --i) {
                    active[i - 1]->post_handle(context);
                }
            }
        } catch (...) {
            context.failure_ = std::current_exception();
            context.response.status(http::http_code::internal_server_error);
            complete();
            throw;
        }

        complete();
        return rainy::utility::move(context.response);
    }

    rain_fn interceptor_registry::instance() -> interceptor_registry & {
        static interceptor_registry registry;
        return registry;
    }

    rain_fn interceptor_registry::resolve(application_context &context) const -> rainy::core::memory::shared_ptr<interceptor_chain> {
        auto chain = rainy::core::memory::make_shared<interceptor_chain>();
        for (const auto &entry: entries_) {
            chain->add(entry.resolve(context));
        }
        return chain;
    }
}
