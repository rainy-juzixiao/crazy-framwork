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
#ifndef RAINY_CORE_ANNOTATIONS_DESCRIPTOR_HPP
#define RAINY_CORE_ANNOTATIONS_DESCRIPTOR_HPP

// Structural descriptor vocabulary shared by C++20 and C++26. Contains no
// library-specific ownership or reflection. Inline character arrays make a
// named target a structural value (no dangling pointer to a string literal).
namespace rainy::annotations {
    using annotation_index = decltype(sizeof(0));
    inline constexpr annotation_index function_target_index = static_cast<annotation_index>(-1);
    inline constexpr annotation_index type_target_index = static_cast<annotation_index>(-2);
    inline constexpr annotation_index field_target_index = static_cast<annotation_index>(-3);

    struct function_target {};
    template <annotation_index N>
    struct explicit_parameter_names {
        const char *names[N ? N : 1]{};
        static constexpr annotation_index size = N;
    };
    template <typename... Names>
    constexpr auto parameter_names(Names... names) noexcept {
        return explicit_parameter_names<sizeof...(Names)>{{names...}};
    }
    struct indexed_parameter {
        annotation_index index;
    };
    template <annotation_index N>
    struct named_parameter {
        char name[N];
    };

    constexpr function_target for_function() noexcept {
        return {};
    }
    constexpr indexed_parameter for_param_index(annotation_index index) noexcept {
        return {index};
    }

    template <annotation_index N>
    constexpr auto for_param(const char (&name)[N]) noexcept {
        named_parameter<N> target{};
        for (annotation_index i = 0; i < N; ++i) {
            target.name[i] = name[i];
        }
        return target;
    }

    constexpr bool same_name(const char *a, const char *b) noexcept {
        if (!a || !b) {
            return a == b;
        }
        while (*a && *a == *b) {
            ++a;
            ++b;
        }
        return *a == *b;
    }

}

namespace rainy::annotations::implements {
    // Structural pack instead of a runtime tuple: C++26 annotation values must be
    // structural and literal, including all their subobjects.
    template <typename... Values>
    struct annotation_pack;
    template <>
    struct annotation_pack<> {
        template <typename Visitor>
        constexpr void visit(Visitor &&) const {
        }
    };
    template <typename First, typename... Rest>
    struct annotation_pack<First, Rest...> {
        First first;
        annotation_pack<Rest...> rest;
        template <typename Visitor>
        constexpr void visit(Visitor &&visitor) const {
            visitor(first);
            rest.visit(visitor);
        }
    };
    constexpr annotation_pack<> make_pack() {
        return {};
    }
    template <typename First, typename... Rest>
    constexpr auto make_pack(First first, Rest... rest) {
        return annotation_pack<First, Rest...>{first, make_pack(rest...)};
    }
}

namespace rainy::annotations {

    template <typename Target, typename... Values>
    struct attachment {
        Target target;
        implements::annotation_pack<Values...> values;
    };

    template <typename Target, typename... Values>
    constexpr auto attach(Target target, Values... values) {
        return attachment<Target, Values...>{target, implements::make_pack(values...)};
    }

    template <typename... Groups>
    struct attachment_set {
        implements::annotation_pack<Groups...> groups;
    };
    template <typename... Groups>
    constexpr auto attach_multi(Groups... groups) {
        return attachment_set<Groups...>{implements::make_pack(groups...)};
    }

    // Prefer a direct function annotation value or this parameter(...) helper in
    // public code. The previous attachment/set forms stay supported.
    template <annotation_index N, typename... Values>
    constexpr auto parameter(const char (&name)[N], Values... values) {
        static_assert(sizeof...(Values) > 0, "A parameter annotation requires at least one value.");
        return attach(for_param(name), values...);
    }

    template <typename... Values>
    constexpr auto parameter(annotation_index index, Values... values) {
        static_assert(sizeof...(Values) > 0, "A parameter annotation requires at least one value.");
        return attach(for_param_index(index), values...);
    }

    template <typename T>
    inline constexpr bool is_attachment = false;
    template <typename Target, typename... V>
    inline constexpr bool is_attachment<attachment<Target, V...>> = true;

    template <typename T>
    inline constexpr bool is_attachment_set = false;
    template <typename... G>
    inline constexpr bool is_attachment_set<attachment_set<G...>> = true;

    // Normalize either public syntax to a target and a typed annotation value.
    template <typename Descriptor, typename Visitor>
    constexpr void visit_annotation(const Descriptor &descriptor, Visitor &&visitor) {
        if constexpr (is_attachment_set<Descriptor>) {
            descriptor.groups.visit([&](const auto &group) { visit_annotation(group, visitor); });
        } else if constexpr (is_attachment<Descriptor>) {
            descriptor.values.visit([&](const auto &value) { visitor(descriptor.target, value); });
        } else {
            visitor(for_function(), descriptor);
        }
    }

    template <typename Descriptor>
    inline constexpr annotation_index descriptor_count = 1;
    template <typename Target, typename... V>
    inline constexpr annotation_index descriptor_count<attachment<Target, V...>> = sizeof...(V);
    template <typename... G>
    inline constexpr annotation_index descriptor_count<attachment_set<G...>> = (annotation_index{} + ... + descriptor_count<G>);

    // Public annotation contract. Static traits preserve structural types for the
    // native backend; no runtime base state or virtual functions are needed.
    enum class annotation_target : unsigned {
        function = 1,
        parameter = 2,
        both = 3,
        type = 4,
        field = 8
    };

    constexpr annotation_target operator|(annotation_target left, annotation_target right) noexcept {
        return static_cast<annotation_target>(static_cast<unsigned>(left) | static_cast<unsigned>(right));
    }

    template <annotation_target Target, bool Repeatable = false, bool MetadataOnly = false>
    struct annotation {
        static constexpr annotation_target target = Target;
        static constexpr bool repeatable = Repeatable;
        static constexpr bool metadata_only = MetadataOnly;
    };

    template <typename A>
    struct annotation_traits {};
    template <typename A>
        requires requires {
            A::target;
            A::repeatable;
            A::metadata_only;
        }
    struct annotation_traits<A> {
        static constexpr annotation_target target = A::target;
        static constexpr bool repeatable = A::repeatable;
        static constexpr bool metadata_only = A::metadata_only;
    };

    template <typename A>
    concept annotation_type = requires {
        annotation<annotation_traits<A>::target, annotation_traits<A>::repeatable, annotation_traits<A>::metadata_only>{};
    };

    template <typename P>
    inline constexpr bool is_function_target = false;
    template <>
    inline constexpr bool is_function_target<void> = true;

    template <typename A, annotation_target Actual>
    constexpr bool target_allows() {
        if constexpr (!annotation_type<A>) {
            return false;
        } else {
            return (static_cast<unsigned>(annotation_traits<A>::target) & static_cast<unsigned>(Actual)) ==
                   static_cast<unsigned>(Actual);
        }
    }

    // Caller-owned application state plus the selected argument index. The
    // application and annotation agree on the actual state type.
    struct annotation_context {
        void *data{};
        annotation_index index{function_target_index};
        template <typename State>
        State &as() const {
            return *static_cast<State *>(data);
        }
    };

    // An optional typed specialization. Missing specialization does not make a
    // metadata-only annotation invalid.
    template <typename Annotation, typename Parameter>
    struct anno_processor;

    template <typename A, typename P>
    concept member_prepare = requires(const A &a, annotation_context &ctx) { a.template prepare<P>(ctx); };
    template <typename A, typename P>
    concept member_execute = requires(const A &a, annotation_context &ctx) { a.template execute<P>(ctx); };
    template <typename A, typename P>
    concept adapter_prepare = requires(const A &a, annotation_context &ctx) { anno_processor<A, P>{}.prepare(a, ctx); };
    template <typename A, typename P>
    concept adapter_execute = requires(const A &a, annotation_context &ctx) { anno_processor<A, P>{}.execute(a, ctx); };
    // Compatibility with existing external processors accepting raw context.
    template <typename A, typename P>
    concept legacy_prepare = requires(const A &a, void *ctx) { anno_processor<A, P>{}.prepare(a, ctx); };
    template <typename A, typename P>
    concept legacy_execute = requires(const A &a, void *ctx) { anno_processor<A, P>{}.execute(a, ctx); };

    template <typename A, typename P, annotation_target Actual>
    concept annotation_for_target = annotation_type<A> && target_allows<A, Actual>() &&
                                    (annotation_traits<A>::metadata_only || member_prepare<A, P> || member_execute<A, P> ||
                                     adapter_prepare<A, P> || adapter_execute<A, P> || legacy_prepare<A, P> || legacy_execute<A, P>);

    template <typename A, typename P>
    concept annotation_for = annotation_for_target < A,
            P, is_function_target<P> ? annotation_target::function : annotation_target::parameter > ;

    template <typename A, typename T>
    concept type_annotation_for = annotation_for_target<A, T, annotation_target::type>;

    template <typename A>
    inline constexpr unsigned char annotation_identity_token{};

    // Only explicitly shared annotation contracts may match across linked images.
    // Names generated by a compiler are diagnostic, never stable contract identifiers.
    template <typename T>
    struct annotation_identity_contract {
        static constexpr const char *name = nullptr;
        static constexpr unsigned int abi_version = 0;
    };

    struct annotation_identity {
        const void *local_key{};
        const char *contract{};
        unsigned int abi_version{};
        annotation_index size{};
        annotation_index alignment{};

        template <typename T>
        static constexpr auto of() noexcept -> annotation_identity {
            using identity = annotation_identity_contract<T>;
            return {&annotation_identity_token<T>, identity::name, identity::abi_version, sizeof(T), alignof(T)};
        }

        constexpr auto matches(annotation_identity other) const noexcept -> bool {
            if (!contract && !other.contract) {
                return local_key != nullptr && local_key == other.local_key;
            }
            // Explicit contracts must also be checked when a dynamic linker
            // happens to coalesce the address of their template token.
            if (!contract || !*contract || !other.contract || !*other.contract || !abi_version || abi_version != other.abi_version ||
                size != other.size || alignment != other.alignment) {
                return false;
            }
            auto left = contract;
            auto right = other.contract;
            while (*left && *left == *right) {
                ++left;
                ++right;
            }
            return *left == '\0' && *right == '\0';
        }
    };

    struct annotation_occurrence {
        annotation_index index;
        annotation_identity identity;
    };

    template <typename A>
    constexpr annotation_occurrence occurrence_at(annotation_index index) {
        return {index, annotation_identity::of<A>()};
    }
    template <typename A>
    constexpr bool can_repeat() {
        if constexpr (annotation_type<A>) {
            return annotation_traits<A>::repeatable;
        } else {
            return false;
        }
    }
    constexpr bool same_occurrence(annotation_occurrence a, annotation_occurrence b) {
        return a.index == b.index && a.identity.matches(b.identity);
    }

    struct processor_dispatch {
        using thunk = void (*)(const void *, annotation_context &);
        thunk prepare{};
        thunk execute{};
    };

    template <typename A, typename P, annotation_target Actual>
    constexpr processor_dispatch processor_for_target() noexcept {
        processor_dispatch result{};
        if constexpr (annotation_for_target<A, P, Actual>) {
            if constexpr (!annotation_traits<A>::metadata_only) {
                if constexpr (member_prepare<A, P> || adapter_prepare<A, P> || legacy_prepare<A, P>) {
                    result.prepare = +[](const void *raw, annotation_context &ctx) {
                        const auto &value = *static_cast<const A *>(raw);
                        if constexpr (member_prepare<A, P>) {
                            value.template prepare<P>(ctx);
                        } else if constexpr (adapter_prepare<A, P>) {
                            anno_processor<A, P>{}.prepare(value, ctx);
                        } else {
                            anno_processor<A, P>{}.prepare(value, ctx.data);
                        }
                    };
                }
                if constexpr (member_execute<A, P> || adapter_execute<A, P> || legacy_execute<A, P>) {
                    result.execute = +[](const void *raw, annotation_context &ctx) {
                        const auto &value = *static_cast<const A *>(raw);
                        if constexpr (member_execute<A, P>) {
                            value.template execute<P>(ctx);
                        } else if constexpr (adapter_execute<A, P>) {
                            anno_processor<A, P>{}.execute(value, ctx);
                        } else {
                            anno_processor<A, P>{}.execute(value, ctx.data);
                        }
                    };
                }
            }
        }
        return result;
    }

    template <typename A, typename P>
    constexpr processor_dispatch processor_for() noexcept {
        return processor_for_target<A, P, is_function_target<P> ? annotation_target::function : annotation_target::parameter>();
    }

    template <typename A, typename T>
    constexpr processor_dispatch type_processor_for() noexcept {
        return processor_for_target<A, T, annotation_target::type>();
    }

    struct processor_binding {
        annotation_index index;
        const void *value; // Borrowed from the backend's metadata storage.
        processor_dispatch dispatch;
        void prepare(void *context) const {
            annotation_context ctx{context, index};
            if (dispatch.prepare) {
                dispatch.prepare(value, ctx);
            }
        }
        void execute(void *context) const {
            annotation_context ctx{context, index};
            if (dispatch.execute) {
                dispatch.execute(value, ctx);
            }
        }
    };
}

#endif
