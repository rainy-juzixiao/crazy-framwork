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
#ifndef RAINY_CORE_ANNOTATIONS_NATIVE_REFLECTION_HPP
#define RAINY_CORE_ANNOTATIONS_NATIVE_REFLECTION_HPP

#include <meta>
#include <rainy/core/annotations/descriptor.hpp>

#if !defined(__cpp_impl_reflection)
#error "The native annotation backend requires C++26 reflection."
#endif

namespace rainy::annotations::native {
}

namespace rainy::annotations::native::implements {
    template <std::meta::info Fn>
    consteval auto annotations() {
        return std::define_static_array(std::meta::annotations_of(Fn));
    }
    template <std::meta::info Fn>
    consteval auto parameters() {
        return std::define_static_array(std::meta::parameters_of(Fn));
    }

    template <std::meta::info Fn, typename Annotation, typename Visitor>
    bool bind(const function_target &, const Annotation &value, Visitor &visitor) {
        if constexpr (annotation_for<Annotation, void>) {
            visitor(value, processor_binding{function_target_index, &value, processor_for<Annotation, void>()});
            return true;
        }
        return false;
    }
    template <std::meta::info Fn, typename Annotation, typename Visitor>
    bool bind(indexed_parameter target, const Annotation &value, Visitor &visitor) {
        annotation_index index = 0;
        bool found = false;
        template for (constexpr auto parameter: parameters<Fn>()) {
            if (index == target.index) {
                using param_type = [:std::meta::type_of(parameter):];
                if constexpr (annotation_for<Annotation, param_type>) {
                    visitor(value, processor_binding{index, &value, processor_for<Annotation, param_type>()});
                    found = true;
                }
            }
            ++index;
        }
        return found;
    }
    template <std::meta::info Fn, annotation_index N, typename Annotation, typename Visitor>
    bool bind(const named_parameter<N> &target, const Annotation &value, Visitor &visitor) {
        annotation_index index = 0;
        bool found = false;
        template for (constexpr auto parameter: parameters<Fn>()) {
            if constexpr (std::meta::has_identifier(parameter)) {
                if (same_name(std::define_static_string(std::meta::identifier_of(parameter)), target.name)) {
                    using param_type = [:std::meta::type_of(parameter):];
                    if constexpr (annotation_for<Annotation, param_type>) {
                        visitor(value, processor_binding{index, &value, processor_for<Annotation, param_type>()});
                        found = true;
                    }
                }
            }
            ++index;
        }
        return found;
    }
    template <std::meta::info Fn>
    consteval annotation_index count_descriptors() {
        annotation_index count{};
        template for (constexpr auto ann: annotations<Fn>()) {
            using value_type = [:std::meta::remove_const(std::meta::type_of(ann)):];
            count += descriptor_count<value_type>;
        }
        return count;
    }
}

namespace rainy::annotations::native {

    // Native signature metadata does not need any caller-supplied names.
    template <std::meta::info Fn>
    consteval auto parameter_reflections() {
        return implements::parameters<Fn>();
    }

    template <std::meta::info Fn>
    consteval auto return_type_reflection() {
        return std::meta::return_type_of(Fn);
    }

}

namespace rainy::annotations::native::implements {
    // Extract real language annotations. Values are retained in static constexpr
    // storage so processor_binding pointers remain valid after this function.
    template <std::meta::info Fn, typename Visitor>
    bool scan_impl(Visitor &&visitor) {
        bool valid = true;
        template for (constexpr auto ann: implements::annotations<Fn>()) {
            using value_type = [:std::meta::remove_const(std::meta::type_of(ann)):];
            static constexpr auto descriptor = std::meta::extract<value_type>(ann);
            visit_annotation(descriptor, [&](const auto &target, const auto &value) {
                valid = implements::bind<Fn>(target, value, visitor) && valid;
            });
        }
        return valid;
    }
    template <std::meta::info Type, typename Visitor>
    bool scan_type_impl(Visitor &&visitor) {
        using owner_type = [:Type:];
        bool valid = true;
        template for (constexpr auto ann: annotations<Type>()) {
            using value_type = [:std::meta::remove_const(std::meta::type_of(ann)):];
            if constexpr (type_annotation_for<value_type, owner_type>) {
                static constexpr auto value = std::meta::extract<value_type>(ann);
                visitor(value, processor_binding{type_target_index, &value, type_processor_for<value_type, owner_type>()});
            } else {
                // Parameter descriptors and function annotations are not type
                // annotations, even when their values otherwise have a contract.
                valid = false;
            }
        }
        return valid;
    }
}

namespace rainy::annotations::native {
    // Validate all targets before exposing any metadata to a consumer. The first
    // pass never calls user code or executes the typed processor thunks.
    template <std::meta::info Fn, typename Visitor>
    bool scan(Visitor &&visitor) {
        constexpr auto capacity = implements::count_descriptors<Fn>();
        annotation_occurrence seen[capacity ? capacity : 1]{};
        annotation_index count{};
        bool repeatability_valid = true;
        if (!implements::scan_impl<Fn>([&]<typename A>(const A &, processor_binding binding) {
                auto occurrence = occurrence_at<A>(binding.index);
                if constexpr (!can_repeat<A>()) {
                    for (annotation_index i = 0; i < count; ++i) {
                        if (same_occurrence(seen[i], occurrence)) {
                            repeatability_valid = false;
                        }
                    }
                }
                seen[count++] = occurrence;
            }) ||
            !repeatability_valid) {
            return false;
        }
        return implements::scan_impl<Fn>(visitor);
    }
    // Native class/type annotations are discovered separately from functions.
    template <std::meta::info Type, typename Visitor>
    bool scan_type(Visitor &&visitor) {
        constexpr auto capacity = implements::annotations<Type>().size();
        annotation_occurrence seen[capacity ? capacity : 1]{};
        annotation_index count{};
        bool repeatability_valid = true;
        if (!implements::scan_type_impl<Type>([&]<typename A>(const A &, processor_binding binding) {
                auto occurrence = occurrence_at<A>(binding.index);
                if constexpr (!can_repeat<A>()) {
                    for (annotation_index i = 0; i < count; ++i) {
                        if (same_occurrence(seen[i], occurrence)) {
                            repeatability_valid = false;
                        }
                    }
                }
                seen[count++] = occurrence;
            }) ||
            !repeatability_valid) {
            return false;
        }
        return implements::scan_type_impl<Type>(visitor);
    }

    template <std::meta::info Field, typename Visitor>
    bool scan_field(Visitor &&visitor) {
        using field_type = [:std::meta::type_of(Field):];
        constexpr auto capacity = implements::annotations<Field>().size();
        annotation_occurrence seen[capacity ? capacity : 1]{};
        annotation_index count{};
        bool valid = true;
        template for (constexpr auto ann: implements::annotations<Field>()) {
            using A = [:std::meta::remove_const(std::meta::type_of(ann)):];
            if constexpr (annotation_for_target<A, field_type, annotation_target::field>) {
                auto occurrence = occurrence_at<A>(field_target_index);
                if constexpr (!can_repeat<A>()) {
                    for (annotation_index i = 0; i < count; ++i) {
                        if (same_occurrence(seen[i], occurrence)) {
                            valid = false;
                        }
                    }
                }
                seen[count++] = occurrence;
            } else {
                valid = false;
            }
        }
        if (!valid) {
            return false;
        }
        template for (constexpr auto ann: implements::annotations<Field>()) {
            using A = [:std::meta::remove_const(std::meta::type_of(ann)):];
            if constexpr (annotation_for_target<A, field_type, annotation_target::field>) {
                static constexpr auto value = std::meta::extract<A>(ann);
                visitor(value, processor_binding{field_target_index, &value,
                                                 processor_for_target<A, field_type, annotation_target::field>()});
            }
        }
        return true;
    }
}

#endif
