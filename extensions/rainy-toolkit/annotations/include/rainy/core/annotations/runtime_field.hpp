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
#ifndef RAINY_CORE_ANNOTATIONS_RUNTIME_FIELD_HPP
#define RAINY_CORE_ANNOTATIONS_RUNTIME_FIELD_HPP

#include <rainy/core/annotations/platform.hpp>
#include <rainy/core/annotations/runtime_member.hpp>
#include <rainy/core/platform.hpp>

namespace rainy::annotations {
    template <typename Owner, auto Field>
    struct runtime_field_identity {};

    struct runtime_field_annotation {
        runtime_annotation_value value;
        processor_dispatch dispatch;
    };

    struct runtime_field_metadata {
        core::text::string_view name;
        core::typeinfo identity;
        annotation_identity identity_key;
        core::typeinfo owner;
        core::typeinfo field_type;
        void *(*address)(void *);
        core::collections::vector<runtime_field_annotation> annotations;

        template <typename Annotation>
        rain_fn find_annotation() const noexcept -> const runtime_field_annotation * {
            for (const auto &entry: annotations) {
                if (entry.value.template get_if<Annotation>()) {
                    return &entry;
                }
            }
            return nullptr;
        }
    };

    template <typename Annotation>
    struct runtime_field_annotation_processor {
        template <auto Field>
        static rain_fn on_register(core::text::string_view, const Annotation &) -> void {
        }
    };

    class runtime_field_registry {
    public:
        RAINY_ANNOTATIONS_API static rain_fn instance() -> runtime_field_registry &;

        template <auto Field, typename... Values>
        rain_fn add_required(core::text::string_view name, const Values &...values) -> bool {
            static_assert(type_traits::primary_types::is_member_object_pointer_v<decltype(Field)>);
            using traits = type_traits::primary_types::member_pointer_traits<decltype(Field)>;
            using owner = typename traits::class_type;
            using field = typename traits::type;
            static_assert(!type_traits::properties::is_const_v<field>, "Annotated fields must be mutable.");
            static_assert((annotation_for_target<Values, field, annotation_target::field> && ...),
                          "Invalid field annotation target or behavior.");
            const auto &identity = core::typeinfo::of<runtime_field_identity<owner, Field>>();
            const auto identity_key = annotation_identity::of<runtime_field_identity<owner, Field>>();
            for (const auto &entry: fields_) {
                if (entry.identity_key.matches(identity_key) && entry.name == name) {
                    return true;
                }
            }
            runtime_field_metadata metadata{name,
                                            identity,
                                            identity_key,
                                            core::typeinfo::of<owner>(),
                                            core::typeinfo::of<field>(),
                                            [](void *object) -> void * { return &(static_cast<owner *>(object)->*Field); },
                                            {}};
            auto append = [&]<typename A>(const A &value) {
                if constexpr (!can_repeat<A>()) {
                    if (metadata.template find_annotation<A>()) {
                        core::exceptions::throw_exception(core::exceptions::logic::logic_error{"Duplicate field annotation."});
                    }
                }
                runtime_field_annotation_processor<A>::template on_register<Field>(name, value);
                metadata.annotations.emplace_back(runtime_field_annotation{
                    runtime_annotation_value::create(value), processor_for_target<A, field, annotation_target::field>()});
            };
            (append(values), ...);
            fields_.emplace_back(utility::move(metadata));
            return true;
        }

        RAINY_NODISCARD rain_fn entries() const noexcept -> const auto & {
            return fields_;
        }

    private:
        core::collections::vector<runtime_field_metadata> fields_;
    };
}

#define RAINY_IMPLEMENTS_ANNOTATE_FIELD(line, field, ...)                                                                             \
    RAINY_IMPLEMENTS_ANNOTATION_MARKER(                                                                                               \
        RAINY_CAT(rainy_field_annotation_marker_, line),                                                                              \
        ::rainy::annotations::runtime_field_registry::instance().add_required<(field)>(#field, __VA_ARGS__))

#define RAINY_ANNOTATE_FIELD(field, ...) RAINY_IMPLEMENTS_ANNOTATE_FIELD(__LINE__, field, __VA_ARGS__)

#endif
