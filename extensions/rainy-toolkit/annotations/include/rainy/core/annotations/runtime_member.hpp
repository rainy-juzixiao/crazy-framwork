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
#ifndef RAINY_CORE_ANNOTATIONS_RUNTIME_MEMBER_HPP
#define RAINY_CORE_ANNOTATIONS_RUNTIME_MEMBER_HPP

#include <rainy/core/annotations/descriptor.hpp>
#include <rainy/core/annotations/implements/marker.hpp>
#include <rainy/core/annotations/platform.hpp>
#include <rainy/core/collections/vector.hpp>
#include <rainy/core/diagnostics/exceptions.hpp>
#include <rainy/core/memory/shared_ptr.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/string_view.hpp>
#include <rainy/core/type_traits.hpp>
#include <rainy/core/typeinfo.hpp>

namespace rainy::annotations {

    // Compile-time member identity and complete signature, obtained from Rainy's
    // existing member/function traits rather than repeated in the annotation.
    template <auto Member, typename... AnnotationTypes>
    struct runtime_member_traits {
        using pointer_type = decltype(Member);
        using function_traits = type_traits::primary_types::function_traits<pointer_type>;
        static_assert(function_traits::valid && function_traits::is_member_function_pointer,
                      "Runtime member annotations require a non-static member function pointer.");

        using owner_type = typename type_traits::primary_types::member_pointer_traits<pointer_type>::class_type;
        using return_type = typename function_traits::return_type;
        using argument_list = typename function_traits::argument_list;
        using annotation_types = type_traits::other_trans::type_list<AnnotationTypes...>;

        static constexpr auto member = Member;
        static constexpr auto arity = function_traits::arity;
    };

    template <auto Member>
    struct runtime_member_identity {};

    inline rain_fn same_runtime_type(const core::typeinfo &left, const core::typeinfo &right) noexcept -> bool {
        return left.hash_code() == right.hash_code() && left.name() == right.name();
    }

    // Own a typed annotation payload without interpreting it or erasing a Rainy
    // shared_ptr to void. Queries verify exact local identity before access.
    class runtime_annotation_value {
    public:
        template <typename Annotation>
        static rain_fn create(Annotation &&value) -> runtime_annotation_value {
            using value_type = type_traits::other_trans::decay_t<Annotation>;
            return runtime_annotation_value{core::typeinfo::of<value_type>(), annotation_identity::of<value_type>(),
                                            core::memory::make_shared<model<value_type>>(utility::forward<Annotation>(value))};
        }

        RAINY_NODISCARD rain_fn type() const noexcept -> const core::typeinfo & {
            return type_;
        }

        template <typename Annotation>
        RAINY_NODISCARD rain_fn get_if() const noexcept -> const Annotation * {
            if (!identity_.matches(annotation_identity::of<Annotation>())) {
                return nullptr;
            }
            return &static_cast<const model<Annotation> *>(storage_.get())->value;
        }

    private:
        struct storage {
            virtual ~storage() = default;
        };

        template <typename Annotation>
        struct model final : storage {
            template <typename Value>
            explicit model(Value &&annotation) : value(utility::forward<Value>(annotation)) {
            }

            Annotation value;
        };

        runtime_annotation_value(const core::typeinfo &type, annotation_identity identity, core::memory::shared_ptr<storage> value) :
            type_(type), identity_(identity), storage_(utility::move(value)) {
        }

        core::typeinfo type_;
        annotation_identity identity_;
        core::memory::shared_ptr<storage> storage_;
    };

    struct runtime_parameter_annotation {
        annotation_index index;
        runtime_annotation_value value;
        processor_dispatch dispatch;

        template <typename Annotation>
        RAINY_NODISCARD rain_fn get_if() const noexcept -> const Annotation * {
            return value.template get_if<Annotation>();
        }
    };

    struct runtime_member_metadata {
        core::text::string_view name;
        core::typeinfo identity;
        // GCC can print identical type names for two overloaded members.
        annotation_identity identity_key;
        core::typeinfo owner;
        core::typeinfo signature;
        core::typeinfo return_type;
        core::collections::vector<core::typeinfo> argument_types;
        core::collections::vector<runtime_annotation_value> annotations;
        core::collections::vector<core::text::string_view> parameter_names;
        core::collections::vector<runtime_parameter_annotation> parameter_annotations;
        core::collections::vector<processor_binding> processors;

        template <typename Annotation>
        RAINY_NODISCARD rain_fn get_parameter_annotation(annotation_index index) const noexcept -> const Annotation * {
            for (const auto &entry: parameter_annotations) {
                if (entry.index == index) {
                    if (const auto *value = entry.template get_if<Annotation>()) {
                        return value;
                    }
                }
            }
            return nullptr;
        }

        template <typename Annotation>
        RAINY_NODISCARD rain_fn get_annotation() const noexcept -> const Annotation * {
            for (const auto &entry: annotations) {
                if (const auto *annotation = entry.template get_if<Annotation>()) {
                    return annotation;
                }
            }
            return nullptr;
        }
    };

    // Consumers can specialize this typed extension point independently. The
    // generic registry does not depend on an IoC container or a web framework.
    template <typename Annotation>
    struct runtime_annotation_processor {
        template <auto Member>
        static rain_fn on_register(const Annotation &) -> void {
        }
    };

    class runtime_member_registry {
    public:
        RAINY_ANNOTATIONS_API static rain_fn instance() -> runtime_member_registry &;

        template <auto Member, typename... Annotations>
        rain_fn add(core::text::string_view name, Annotations &&...values) -> bool {
            return add_flat<Member>(name, parameter_names(), utility::forward<Annotations>(values)...);
        }

        template <auto Member, annotation_index N, typename... Annotations>
        rain_fn add(core::text::string_view name, explicit_parameter_names<N> names, Annotations &&...values) -> bool {
            return add_flat<Member>(name, names, utility::forward<Annotations>(values)...);
        }

        // Compatibility with the earlier grouped spelling.
        template <auto Member, annotation_index N, typename... Groups>
        rain_fn add_grouped(core::text::string_view name, explicit_parameter_names<N> names,
                            const attachment_set<Groups...> &descriptors) -> bool {
            return add_flat<Member>(name, names, descriptors);
        }

        template <auto Member, typename... Values>
        rain_fn add_required(core::text::string_view name, Values &&...values) -> bool {
            if (!add<Member>(name, utility::forward<Values>(values)...)) {
                core::exceptions::throw_exception(core::exceptions::logic::logic_error{
                    "Invalid required annotation: target, contract, behavior, or repeatability."});
            }
            return true;
        }

        template <auto Member>
        RAINY_NODISCARD rain_fn find() const noexcept -> const runtime_member_metadata * {
            const auto identity = annotation_identity::of<runtime_member_identity<Member>>();
            for (const auto &member: members_) {
                if (member.identity_key.matches(identity)) {
                    return &member;
                }
            }
            return nullptr;
        }

        RAINY_NODISCARD rain_fn entries() const noexcept -> const auto & {
            return members_;
        }

    private:
        template <auto Member, annotation_index N, typename... Annotations>
        rain_fn add_flat(core::text::string_view name, explicit_parameter_names<N> names, const Annotations &...values) -> bool {
            using traits = runtime_member_traits<Member>;
            static_assert(N == 0 || N == traits::arity, "Supply either no parameter names or all names.");
            auto metadata = create_metadata<Member>(name);
            for (annotation_index i = 0; i < N; ++i) {
                if (!names.names[i] || !*names.names[i]) {
                    return false;
                }
                for (annotation_index j = 0; j < i; ++j) {
                    if (same_name(names.names[i], names.names[j])) {
                        return false;
                    }
                }
                metadata.parameter_names.emplace_back(names.names[i]);
            }
            bool valid = true;
            core::collections::vector<annotation_occurrence> occurrences;
            auto validate = [&]<typename Target, typename A>(const Target &target, const A &) {
                annotation_index index{};
                if (!resolve_target(target, metadata, index) || !validate_target<Member, A>(target, index)) {
                    valid = false;
                    return;
                }
                auto occurrence = occurrence_at<A>(index);
                if constexpr (!can_repeat<A>()) {
                    for (const auto &previous: occurrences) {
                        if (same_occurrence(previous, occurrence)) {
                            valid = false;
                            return;
                        }
                    }
                }
                occurrences.emplace_back(occurrence);
            };
            (visit_annotation(values, validate), ...);
            if (!valid) {
                return false;
            }
            auto append = [&](const auto &target, const auto &value) {
                annotation_index index{};
                resolve_target(target, metadata, index);
                append_target<Member>(metadata, target, index, value);
            };
            (visit_annotation(values, append), ...);
            members_.emplace_back(utility::move(metadata));
            return true;
        }

        template <typename A, typename... Args>
        static rain_fn valid_parameter(annotation_index index, type_traits::other_trans::type_list<Args...>) -> bool {
            annotation_index current{};
            return ((current++ == index && annotation_for<A, Args>) || ...);
        }
        template <auto Member, typename A>
        static rain_fn validate_target(function_target, annotation_index) -> bool {
            return annotation_for<A, void>;
        }
        template <auto Member, typename A, typename Target>
        static rain_fn validate_target(const Target &, annotation_index index) -> bool {
            return valid_parameter<A>(index, typename runtime_member_traits<Member>::argument_list{});
        }

        template <auto Member, typename Annotation>
        static rain_fn append_target(runtime_member_metadata &metadata, function_target, annotation_index, const Annotation &value)
            -> void {
            if constexpr (annotation_for<Annotation, void>) {
                append_annotation<Member>(metadata, value);
            }
        }

        template <auto Member, typename Target, typename Annotation>
        static rain_fn append_target(runtime_member_metadata &metadata, const Target &, annotation_index index,
                                     const Annotation &value) -> void {
            append_parameter(metadata, index, value, typename runtime_member_traits<Member>::argument_list{});
        }

        template <auto Member>
        static rain_fn create_metadata(core::text::string_view name) -> runtime_member_metadata {
            using traits = runtime_member_traits<Member>;
            runtime_member_metadata metadata{name,
                                             core::typeinfo::of<runtime_member_identity<Member>>(),
                                             annotation_identity::of<runtime_member_identity<Member>>(),
                                             core::typeinfo::of<typename traits::owner_type>(),
                                             core::typeinfo::of<typename traits::pointer_type>(),
                                             core::typeinfo::of<typename traits::return_type>(),
                                             {},
                                             {},
                                             {},
                                             {},
                                             {}};
            append_arguments(metadata, typename traits::argument_list{});
            return metadata;
        }

        static rain_fn resolve_target(function_target, const runtime_member_metadata &, annotation_index &index) -> bool {
            index = function_target_index;
            return true;
        }

        static rain_fn resolve_target(indexed_parameter target, const runtime_member_metadata &metadata, annotation_index &index)
            -> bool {
            index = target.index;
            return index < metadata.argument_types.size();
        }

        template <annotation_index N>
        static rain_fn resolve_target(const named_parameter<N> &target, const runtime_member_metadata &metadata,
                                      annotation_index &index) -> bool {
            for (index = 0; index < metadata.parameter_names.size(); ++index) {
                if (metadata.parameter_names[index] == target.name) {
                    return true;
                }
            }
            return false;
        }

        template <typename Annotation, typename... Arguments>
        static rain_fn append_parameter(runtime_member_metadata &metadata, annotation_index index, const Annotation &value,
                                        type_traits::other_trans::type_list<Arguments...>) -> void {
            annotation_index current{};
            auto append = [&]<typename Argument>() {
                if (current++ != index) {
                    return;
                }
                if constexpr (annotation_for<Annotation, Argument>) {
                    auto stored = runtime_annotation_value::create(value);
                    auto dispatch = processor_for<Annotation, Argument>();
                    metadata.processors.emplace_back(processor_binding{index, stored.template get_if<Annotation>(), dispatch});
                    metadata.parameter_annotations.emplace_back(runtime_parameter_annotation{index, utility::move(stored), dispatch});
                }
            };
            (append.template operator()<Arguments>(), ...);
        }

        template <typename... Arguments>
        static rain_fn append_arguments(runtime_member_metadata &metadata, type_traits::other_trans::type_list<Arguments...>) -> void {
            (metadata.argument_types.emplace_back(core::typeinfo::of<Arguments>()), ...);
        }

        template <auto Member, typename Annotation>
        static rain_fn append_annotation(runtime_member_metadata &metadata, Annotation &&value) -> void {
            using value_type = type_traits::other_trans::decay_t<Annotation>;
            auto stored = runtime_annotation_value::create(utility::forward<Annotation>(value));
            runtime_annotation_processor<value_type>::template on_register<Member>(*stored.template get_if<value_type>());
            auto dispatch = processor_for<value_type, void>();
            metadata.processors.emplace_back(processor_binding{function_target_index, stored.template get_if<value_type>(), dispatch});
            metadata.annotations.emplace_back(utility::move(stored));
        }

        core::collections::vector<runtime_member_metadata> members_;
    };

}

// One annotation pack per line. Member is a member-pointer NTTP expression;
// annotations are ordinary typed values. The variadic tail preserves commas
// in template argument lists. Wrap a complex overloaded pointer expression
// in parentheses so the preprocessor treats it as a single argument.
//
#define RAINY_IMPLEMENTS_ANNOTATE_MEMBER(line, member, ...)                                                                           \
    RAINY_IMPLEMENTS_ANNOTATION_MARKER(                                                                                               \
        RAINY_CAT(rainy_member_annotation_marker_, line),                                                                             \
        ::rainy::annotations::runtime_member_registry::instance().add_required<(member)>(#member, __VA_ARGS__))

#define RAINY_ANNOTATE_MEMBER(member, ...) RAINY_IMPLEMENTS_ANNOTATE_MEMBER(__LINE__, member, __VA_ARGS__)

// Grouped descriptor adapter for C++20: names are explicit because ordinary
// C++20 member pointers do not preserve source-level parameter identifiers.
#define RAINY_IMPLEMENTS_ANNOTATE_GROUPED(line, member, names, ...)                                                                   \
    RAINY_IMPLEMENTS_ANNOTATION_MARKER(                                                                                               \
        RAINY_CAT(rainy_member_annotation_marker_, line),                                                                             \
        ::rainy::annotations::runtime_member_registry::instance().add_required<(member)>(#member, names, __VA_ARGS__))

#define RAINY_ANNOTATE_MEMBER_GROUPED(member, names, ...) RAINY_IMPLEMENTS_ANNOTATE_GROUPED(__LINE__, member, names, __VA_ARGS__)

#endif
