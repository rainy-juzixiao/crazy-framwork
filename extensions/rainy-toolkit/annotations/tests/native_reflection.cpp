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
#include <rainy/core/annotations/implements/marker.hpp>
#include <rainy/core/annotations/native_reflection.hpp>

using namespace rainy::annotations;
struct required {
    static constexpr auto target = rainy::annotations::annotation_target::parameter;
    static constexpr bool repeatable = false, metadata_only = false;
};
struct default_value {
    static constexpr auto target = rainy::annotations::annotation_target::parameter;
    static constexpr bool repeatable = false, metadata_only = false;
    int value;
};
struct tag {
    static constexpr auto target = rainy::annotations::annotation_target::both;
    static constexpr bool repeatable = false, metadata_only = true;
    int value;
};
struct route_marker {
    static constexpr auto target = rainy::annotations::annotation_target::function;
    static constexpr bool repeatable = false, metadata_only = true;
    char path[32]{};
    template <annotation_index N>
    constexpr route_marker(const char (&name)[N]) {
        static_assert(N <= sizeof(path));
        for (annotation_index i = 0; i < N; ++i) {
            path[i] = name[i];
        }
    }
};
struct state {
    int prepared{}, executed{}, value{};
};

template <typename P>
struct rainy::annotations::anno_processor<required, P> {
    void prepare(const required &, void *ctx) {
        ++static_cast<state *>(ctx)->prepared;
    }
    void execute(const required &, void *ctx) {
        ++static_cast<state *>(ctx)->executed;
    }
};
template <>
struct rainy::annotations::anno_processor<default_value, int> {
    void prepare(const default_value &, void *ctx) {
        ++static_cast<state *>(ctx)->prepared;
    }
    void execute(const default_value &v, void *ctx) {
        auto &s = *static_cast<state *>(ctx);
        ++s.executed;
        s.value = v.value;
    }
};

[[= route_marker("/hello")]][[= tag{9}]][[= parameter("page", required{}, tag{4})]][[= parameter(1, default_value{7})]] void handler(
    int page, int count) {
}

[[= parameter("absent", required{})]] void invalid(int page) {
}

[[= attach_multi(attach(for_param("page"), required{}))]] void legacy(int page) {
}

[[= tag{3}]] int typed(int page, const long &count) {
    return page + count;
}

namespace marker_reflection_test {
    int registers{};
    bool register_marker() {
        ++registers;
        return true;
    }

    struct host {
        RAINY_IMPLEMENTS_ANNOTATION_MARKER(marker, register_marker())
        int value;
        int method() const {
            return value;
        }
    };

    consteval bool marker_is_only_a_nested_type() {
        using namespace std::meta;
        constexpr auto access = access_context::unchecked();
        if (static_data_members_of(^^host, access).size() != 0 || nonstatic_data_members_of(^^host, access).size() != 1) {
            return false;
        }
        bool saw_marker_type = false;
        for (auto member: members_of(^^host, access)) {
            if (member == ^^host::marker) {
                saw_marker_type = is_type(member);
            }
            if (has_identifier(member) && (identifier_of(member) == "register_annotation" || identifier_of(member) == "registered")) {
                return false;
            }
        }
        return saw_marker_type;
    }
    static_assert(marker_is_only_a_nested_type());
}
int main() {
    if (marker_reflection_test::registers != 1) {
        return 4;
    }
    static_assert(native::parameter_reflections<^^handler>().size() == 2);
    static_assert(std::meta::type_of(native::parameter_reflections<^^handler>()[0]) == ^^int);
    static_assert(native::return_type_reflection<^^handler>() == ^^void);
    state s{};
    int count = 0, valid_tag = 0, parameter_tag = 0, route_count = 0;
    bool valid = native::scan<^^handler>([&](const auto &value, processor_binding binding) {
        ++count;
        if constexpr (requires { value.value; }) {
            if (binding.index == function_target_index && value.value == 9) {
                ++valid_tag;
            }
            if (binding.index == 0 && value.value == 4) {
                ++parameter_tag;
            }
        }
        if constexpr (requires { value.path; }) {
            if (binding.index == function_target_index && same_name(value.path, "/hello")) {
                ++route_count;
            }
        }
        binding.prepare(&s);
        binding.execute(&s);
    });
    if (!valid || count != 5 || valid_tag != 1 || parameter_tag != 1 || route_count != 1 || s.prepared != 2 || s.executed != 2 ||
        s.value != 7) {
        return 1;
    }
    if (native::scan<^^invalid>([](const auto &, processor_binding) {})) {
        return 2;
    }
    int legacy_count = 0;
    if (!native::scan<^^legacy>([&](const auto &, processor_binding binding) {
            if (binding.index == 0) {
                ++legacy_count;
            }
        }) ||
        legacy_count != 1) {
        return 3;
    }
    static_assert(std::meta::type_of(native::parameter_reflections<^^typed>()[1]) == ^^const long &);
    static_assert(native::return_type_reflection<^^typed>() == ^^int);
    return 0;
}
