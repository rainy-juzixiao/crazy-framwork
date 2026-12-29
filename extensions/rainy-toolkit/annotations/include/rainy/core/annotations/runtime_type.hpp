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
#ifndef RAINY_CORE_ANNOTATIONS_RUNTIME_TYPE_HPP
#define RAINY_CORE_ANNOTATIONS_RUNTIME_TYPE_HPP

#include <rainy/core/annotations/platform.hpp>
#include <rainy/core/annotations/runtime_member.hpp>
#include <rainy/core/platform.hpp>

namespace rainy::annotations {

    struct runtime_type_metadata {
        core::typeinfo identity;
        annotation_identity identity_key;
        core::collections::vector<runtime_annotation_value> annotations;
        core::collections::vector<processor_binding> processors;

        template <typename Annotation>
        RAINY_NODISCARD rain_fn get_annotation() const noexcept -> const Annotation * {
            for (const auto &value: annotations) {
                if (const auto *annotation = value.template get_if<Annotation>()) {
                    return annotation;
                }
            }
            return nullptr;
        }
    };

    // Class metadata has a separate registry and target from member/parameter
    // metadata. One declaration per type, with any number of typed values.
    template <typename Annotation>
    struct runtime_type_annotation_processor {
        template <typename Type>
        static rain_fn on_register(const Annotation &) -> void {
        }
    };

    class runtime_type_registry {
    public:
        RAINY_ANNOTATIONS_API static rain_fn instance() -> runtime_type_registry &;

        template <typename Type, typename... Values>
        rain_fn add(const Values &...values) -> bool {
            if (find<Type>()) {
                return false;
            }
            bool valid = true;
            core::collections::vector<annotation_occurrence> occurrences;
            auto validate = [&]<typename A>(const A &) {
                if constexpr (!type_annotation_for<A, Type>) {
                    valid = false;
                } else {
                    const auto occurrence = occurrence_at<A>(type_target_index);
                    if constexpr (!can_repeat<A>()) {
                        for (const auto &previous: occurrences) {
                            if (same_occurrence(previous, occurrence)) {
                                valid = false;
                            }
                        }
                    }
                    occurrences.emplace_back(occurrence);
                }
            };
            (validate(values), ...);
            if (!valid) {
                return false;
            }

            runtime_type_metadata metadata{core::typeinfo::of<Type>(), annotation_identity::of<Type>(), {}, {}};
            auto append = [&]<typename A>(const A &value) {
                if constexpr (type_annotation_for<A, Type>) {
                    auto stored = runtime_annotation_value::create(value);
                    runtime_type_annotation_processor<A>::template on_register<Type>(*stored.template get_if<A>());
                    metadata.processors.emplace_back(
                        processor_binding{type_target_index, stored.template get_if<A>(), type_processor_for<A, Type>()});
                    metadata.annotations.emplace_back(utility::move(stored));
                }
            };
            (append(values), ...);
            types_.emplace_back(utility::move(metadata));
            return true;
        }

        template <typename Type, typename... Values>
        rain_fn add_required(const Values &...values) -> bool {
            if (!add<Type>(values...)) {
                core::exceptions::throw_exception(core::exceptions::logic::logic_error{
                    "Invalid required type annotation: target, contract, behavior, or repeatability."});
            }
            return true;
        }

        RAINY_NODISCARD rain_fn find(const core::typeinfo &type) const noexcept -> const runtime_type_metadata * {
            const runtime_type_metadata *result = nullptr;
            for (const auto &metadata: types_) {
                if (same_runtime_type(metadata.identity, type)) {
                    if (result) {
                        return nullptr;
                    }
                    result = &metadata;
                }
            }
            return result;
        }

        template <typename Type>
        RAINY_NODISCARD rain_fn find() const noexcept -> const runtime_type_metadata * {
            const auto identity = annotation_identity::of<Type>();
            for (const auto &metadata: types_) {
                if (metadata.identity_key.matches(identity)) {
                    return &metadata;
                }
            }
            return nullptr;
        }

    private:
        core::collections::vector<runtime_type_metadata> types_;
    };
}

// The same nested type marker as the member annotation, without objects or
// virtual methods on the annotated host itself.
#define RAINY_IMPLEMENTS_ANNOTATE_TYPE(line, type, ...)                                                                               \
    RAINY_IMPLEMENTS_ANNOTATION_MARKER(RAINY_CAT(rainy_type_annotation_marker_, line),                                                \
                                       ::rainy::annotations::runtime_type_registry::instance().add_required<type>(__VA_ARGS__))

#define RAINY_ANNOTATE_TYPE(type, ...) RAINY_IMPLEMENTS_ANNOTATE_TYPE(__LINE__, type, __VA_ARGS__)

#endif
