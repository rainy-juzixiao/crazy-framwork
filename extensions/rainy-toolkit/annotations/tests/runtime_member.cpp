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
#include <rainy/core/annotations/runtime_type.hpp>
#include <rainy/core/container/pair.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/print.hpp>
#include <rainy/core/text/string_view.hpp>
#include <rainy/core/type_traits.hpp>

struct required {
    static constexpr auto target = rainy::annotations::annotation_target::parameter;
    static constexpr bool repeatable = false, metadata_only = false;
};
struct fallback {
    static constexpr auto target = rainy::annotations::annotation_target::parameter;
    static constexpr bool repeatable = false, metadata_only = false;
    int value;
};
struct invocation_state {
    int prepare{}, execute{}, fallback{};
};

template <typename Param>
struct rainy::annotations::anno_processor<required, Param> {
    rain_fn prepare(const required &, void *ctx) -> void {
        ++static_cast<invocation_state *>(ctx)->prepare;
    }
    rain_fn execute(const required &, void *ctx) -> void {
        ++static_cast<invocation_state *>(ctx)->execute;
    }
};

template <>
struct rainy::annotations::anno_processor<fallback, int> {
    rain_fn prepare(const fallback &, void *ctx) -> void {
        ++static_cast<invocation_state *>(ctx)->prepare;
    }
    rain_fn execute(const fallback &value, void *ctx) -> void {
        auto &s = *static_cast<invocation_state *>(ctx);
        ++s.execute;
        s.fallback = value.value;
    }
};

namespace {
    using namespace rainy::annotations;

    struct description {
        static constexpr auto target = rainy::annotations::annotation_target::function;
        static constexpr bool repeatable = false, metadata_only = true;
        rainy::core::text::string_view text;
    };

    template <typename Key, typename Value>
    struct typed_note {
        static constexpr auto target = rainy::annotations::annotation_target::both;
        static constexpr bool repeatable = false, metadata_only = true;
        int priority;
    };

    using pair_type = rainy::core::container::pair<int, long>;

    class sample {
    public:
        rain_fn calculate(int value, const rainy::core::container::pair<int, long> &pair) const noexcept -> int {
            return value + pair.first;
        }

        RAINY_ANNOTATE_MEMBER(
            (static_cast<int (sample::*)(int, const rainy::core::container::pair<int, long> &) const noexcept>(&sample::calculate)),
            description{"calculation"}, typed_note<int, long>{7})

        RAINY_ANNOTATE_MEMBER(&sample::handler, parameter_names("page", "count"), description{"flat"},
                              parameter("page", required{}, typed_note<int, long>{9}), parameter(1, fallback{7}))
        rain_fn handler(int page, int count) const -> int {
            return page + count;
        }

        RAINY_ANNOTATE_MEMBER(&sample::indexed, parameter(0, fallback{11}))
        rain_fn indexed(int value) const -> int {
            return value;
        }

        RAINY_ANNOTATE_MEMBER_GROUPED(&sample::legacy, parameter_names("value"), attach_multi(attach(for_param("value"), required{})))
        rain_fn legacy(int value) const -> void {
        }

        rain_fn invalid(int page) const -> int {
            return page;
        }

        rain_fn calculate() const -> int {
            return 1;
        }

        RAINY_ANNOTATE_MEMBER((static_cast<int (sample::*)() const>(&sample::calculate)), description{"overload"})
    };

    constexpr auto calculate_member = static_cast<int (sample::*)(int, const pair_type &) const noexcept>(&sample::calculate);
    constexpr auto overloaded_member = static_cast<int (sample::*)() const>(&sample::calculate);

    struct identity_note {
        static constexpr auto target = annotation_target::type;
        static constexpr bool repeatable = false, metadata_only = true;
        int value;
    };

    template <auto Member>
    struct member_note {
        int value;
    };

    static_assert(!annotation_identity::of<runtime_member_identity<calculate_member>>().matches(
        annotation_identity::of<runtime_member_identity<overloaded_member>>()));
    static_assert(annotation_identity::of<runtime_member_identity<calculate_member>>().matches(
        annotation_identity::of<runtime_member_identity<calculate_member>>()));

    using traits = rainy::annotations::runtime_member_traits<calculate_member, description, typed_note<int, long>>;
    static_assert(traits::arity == 2);
    static_assert(rainy::type_traits::type_relations::is_same_v<traits::owner_type, sample>);
    static_assert(rainy::type_traits::type_relations::is_same_v<traits::return_type, int>);
    static_assert(rainy::type_traits::type_relations::is_same_v<traits::argument_list,
                                                                rainy::type_traits::other_trans::type_list<int, const pair_type &>>);
    static_assert(rainy::type_traits::type_relations::is_same_v<
                  traits::annotation_types, rainy::type_traits::other_trans::type_list<description, typed_note<int, long>>>);

}

rain_fn main() -> int {
    using namespace rainy::annotations;
    const auto &registry = runtime_member_registry::instance();
    const auto payload = runtime_annotation_value::create(member_note<calculate_member>{42});
    const auto *correct = payload.get_if<member_note<calculate_member>>();
    if (!correct || correct->value != 42 || payload.get_if<member_note<overloaded_member>>()) {
        return 9;
    }
    auto &type_registry = runtime_type_registry::instance();
    using first_type = member_note<calculate_member>;
    using second_type = member_note<overloaded_member>;
    if (!type_registry.add<first_type>(identity_note{1}) || !type_registry.add<second_type>(identity_note{2})) {
        return 10;
    }
    const auto *first_metadata = type_registry.find<first_type>();
    const auto *second_metadata = type_registry.find<second_type>();
    if (!first_metadata || !second_metadata || first_metadata == second_metadata ||
        first_metadata->get_annotation<identity_note>()->value != 1 || second_metadata->get_annotation<identity_note>()->value != 2) {
        return 11;
    }
    const auto &first_typeinfo = rainy_typeid(first_type);
    if (same_runtime_type(first_typeinfo, rainy_typeid(second_type)) && type_registry.find(first_typeinfo)) {
        return 12;
    }
    const auto *member = registry.find<calculate_member>();
    if (!member || member->argument_types.size() != 2 || member->annotations.size() != 2) {
        return 1;
    }

    if (!same_runtime_type(member->owner, rainy_typeid(sample)) || !same_runtime_type(member->return_type, rainy_typeid(int)) ||
        !same_runtime_type(member->argument_types[1], rainy_typeid(const pair_type &))) {
        return 2;
    }

    const auto *label = member->get_annotation<description>();
    const auto *note = member->get_annotation<typed_note<int, long>>();
    if (!label || label->text != "calculation" || !note || note->priority != 7 || member->get_annotation<typed_note<long, int>>()) {
        return 3;
    }

    const auto *overload = registry.find<overloaded_member>();
    if (!overload || !overload->argument_types.empty() || !overload->get_annotation<description>() ||
        overload->get_annotation<description>()->text != "overload") {
        return 4;
    }

    const auto *grouped = registry.find<&sample::handler>();
    if (!grouped || grouped->argument_types.size() != 2 || grouped->parameter_names.size() != 2 ||
        grouped->parameter_names[0] != "page" || !grouped->get_parameter_annotation<required>(0) ||
        !grouped->get_parameter_annotation<fallback>(1) || grouped->get_parameter_annotation<required>(1) ||
        !grouped->get_annotation<description>() || grouped->get_annotation<description>()->text != "flat" ||
        !grouped->get_parameter_annotation<typed_note<int, long>>(0) ||
        grouped->get_parameter_annotation<typed_note<int, long>>(0)->priority != 9) {
        return 5;
    }
    invocation_state state{};
    for (const auto &binding: grouped->processors) {
        binding.prepare(&state);
    }
    for (const auto &binding: grouped->processors) {
        binding.execute(&state);
    }
    if (state.prepare != 2 || state.execute != 2 || state.fallback != 7) {
        return 6;
    }
    if (runtime_member_registry::instance().add_grouped<&sample::invalid>("invalid", parameter_names("page"),
                                                                          attach_multi(attach(for_param("absent"), required{}))) ||
        registry.find<&sample::invalid>()) {
        return 7;
    }

    const auto *indexed = registry.find<&sample::indexed>();
    const auto *legacy = registry.find<&sample::legacy>();
    if (!indexed || !indexed->parameter_names.empty() || !indexed->get_parameter_annotation<fallback>(0) ||
        indexed->get_parameter_annotation<fallback>(0)->value != 11 || !legacy || !legacy->get_parameter_annotation<required>(0)) {
        return 8;
    }
    rainy::core::text::println("Typed annotations discovered: 2 arguments, 2 annotation values, overload independently identified.");
    return 0;
}
