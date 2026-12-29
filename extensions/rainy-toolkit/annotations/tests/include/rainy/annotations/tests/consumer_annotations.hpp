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
#ifndef RAINY_ANNOTATIONS_TESTS_CONSUMER_ANNOTATIONS_HPP
#define RAINY_ANNOTATIONS_TESTS_CONSUMER_ANNOTATIONS_HPP

// This header represents an independent library's annotation API. Neither
// Rainy adapter knows these types, their fields, or their behavior.
#include <rainy/core/annotations/descriptor.hpp>

namespace external_consumer {
    struct context {
        int prepared{};
        int executed{};
        int audit_id{};
        int minimum{};
        int maximum{};
        bool executed_before_prepare{};
    };

    // Preferred self-contained behavior: the type itself declares characteristics
    // and uses a typed template for its behavior.
    struct audit {
        static constexpr auto target = rainy::annotations::annotation_target::function;
        static constexpr bool repeatable = false, metadata_only = false;
        int id;
        template <typename P>
        void prepare(rainy::annotations::annotation_context &handle) const {
            auto &ctx = handle.as<context>();
            ++ctx.prepared;
            ctx.audit_id = id;
        }
        template <typename P>
        void execute(rainy::annotations::annotation_context &handle) const {
            auto &ctx = handle.as<context>();
            if (ctx.prepared != 2 || handle.index != rainy::annotations::function_target_index) {
                ctx.executed_before_prepare = true;
            }
            ++ctx.executed;
        }
    };

    // An external type can retain its existing spelling and opt in through traits.
    template <typename T>
    struct bounds {
        T minimum;
        T maximum;
    };
    struct note {
        static constexpr auto target = rainy::annotations::annotation_target::both;
        static constexpr bool repeatable = true, metadata_only = true;
        char text[16];
    };
    struct unknown {};
    struct no_behavior : rainy::annotations::annotation<rainy::annotations::annotation_target::parameter> {};
    struct self_parameter : rainy::annotations::annotation<rainy::annotations::annotation_target::parameter> {
        template <typename P>
        void execute(rainy::annotations::annotation_context &handle) const {
            auto &ctx = handle.as<context>();
            ++ctx.executed;
            ctx.minimum = static_cast<int>(sizeof(P));
        }
    };

    // Completely user-defined type annotation, not known by either parser.
    struct service_scope {
        static constexpr auto target = rainy::annotations::annotation_target::type;
        static constexpr bool repeatable = false, metadata_only = false;
        int id;
        template <typename Owner>
        void prepare(rainy::annotations::annotation_context &handle) const {
            auto &state = handle.as<context>();
            state.audit_id = id;
            state.maximum = static_cast<int>(sizeof(Owner));
            ++state.prepared;
        }
        template <typename Owner>
        void execute(rainy::annotations::annotation_context &handle) const {
            if (handle.index == rainy::annotations::type_target_index) {
                ++handle.as<context>().executed;
            }
        }
    };

    struct class_note {
        static constexpr auto target = rainy::annotations::annotation_target::type;
        static constexpr bool repeatable = true, metadata_only = true;
        int value;
    };
    // Both backends must produce the same five metadata bindings. Process all
    // prepare calls before executing any (as an application pipeline would).
    inline bool verify_pipeline(const rainy::annotations::processor_binding *bindings, rainy::annotations::annotation_index count) {
        using namespace rainy::annotations;
        if (count != 5) {
            return false;
        }
        annotation_index function_count{}, page_count{}, weight_count{}, active_count{};
        for (annotation_index i = 0; i < count; ++i) {
            const auto &binding = bindings[i];
            if (!binding.value) {
                return false;
            }
            if (binding.index == function_target_index) {
                ++function_count;
            } else if (binding.index == 0) {
                ++page_count;
            } else if (binding.index == 1) {
                ++weight_count;
            } else {
                return false;
            }
            if (binding.dispatch.prepare || binding.dispatch.execute) {
                ++active_count;
            }
            if (binding.index == 1 && (binding.dispatch.prepare || binding.dispatch.execute)) {
                return false;
            }
        }
        if (function_count != 2 || page_count != 2 || weight_count != 1 || active_count != 2) {
            return false;
        }
        context ctx{};
        for (annotation_index i = 0; i < count; ++i) {
            bindings[i].prepare(&ctx);
        }
        if (ctx.prepared != 2 || ctx.executed != 0 || ctx.audit_id != 17) {
            return false;
        }
        for (annotation_index i = 0; i < count; ++i) {
            bindings[i].execute(&ctx);
        }
        return ctx.executed == 2 && !ctx.executed_before_prepare && ctx.audit_id == 17 && ctx.minimum == 3 && ctx.maximum == 9;
    }
}

// Open customization point: external annotation characteristics and behavior
// can be supplied without changing the external value's type or parser.
template <typename T>
struct rainy::annotations::annotation_traits<external_consumer::bounds<T>>
    : rainy::annotations::annotation<rainy::annotations::annotation_target::parameter> {};

template <>
struct rainy::annotations::anno_processor<external_consumer::bounds<int>, int> {
    void prepare(const external_consumer::bounds<int> &, rainy::annotations::annotation_context &handle) {
        ++handle.as<external_consumer::context>().prepared;
    }
    void execute(const external_consumer::bounds<int> &value, rainy::annotations::annotation_context &handle) {
        auto &ctx = handle.as<external_consumer::context>();
        if (ctx.prepared != 2 || handle.index != 0) {
            ctx.executed_before_prepare = true;
        }
        ++ctx.executed;
        ctx.minimum = value.minimum;
        ctx.maximum = value.maximum;
    }
};

static_assert(rainy::annotations::annotation_for<external_consumer::audit, void>);
static_assert(!rainy::annotations::annotation_for<external_consumer::audit, int>);
static_assert(rainy::annotations::annotation_for<external_consumer::bounds<int>, int>);
static_assert(!rainy::annotations::annotation_for<external_consumer::bounds<int>, double>);
static_assert(!rainy::annotations::annotation_type<external_consumer::unknown>);
static_assert(!rainy::annotations::annotation_for<external_consumer::no_behavior, int>);
static_assert(rainy::annotations::annotation_for<external_consumer::self_parameter, double>);

static_assert(rainy::annotations::type_annotation_for<external_consumer::service_scope, int>);
static_assert(!rainy::annotations::annotation_for<external_consumer::service_scope, int>);
static_assert(!rainy::annotations::type_annotation_for<external_consumer::audit, int>);

#endif
