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
#ifndef CRAZY_EXAMPLES_ANNOTATION_BEHAVIOR_ANNOTATIONS_HPP
#define CRAZY_EXAMPLES_ANNOTATION_BEHAVIOR_ANNOTATIONS_HPP

#include <rainy/core/annotations/descriptor.hpp>

// Shared structural descriptors: both examples exercise exactly the same behavior.
namespace crazy::examples::annotation_behavior {
    using namespace rainy::annotations;
    struct invocation {
        int service_id{};
        int page{-3};
        bool prepared{};
    };

    struct service_scope {
        static constexpr auto target = annotation_target::type;
        static constexpr bool repeatable = false, metadata_only = false;
        int id;

        template <typename Owner>
        void execute(annotation_context &context) const {
            context.as<invocation>().service_id = id;
        }
    };

    struct audit : annotation<annotation_target::function> {
        template <typename Parameter>
        void prepare(annotation_context &context) const {
            context.as<invocation>().prepared = true;
        }
    };

    struct minimum_page {
        int value;
    };

}

// A pre-existing annotation value can opt in with an external typed processor.
template <>
struct rainy::annotations::annotation_traits<crazy::examples::annotation_behavior::minimum_page>
    : rainy::annotations::annotation<rainy::annotations::annotation_target::parameter> {};

template <>
struct rainy::annotations::anno_processor<crazy::examples::annotation_behavior::minimum_page, int> {
    void execute(const crazy::examples::annotation_behavior::minimum_page &minimum, rainy::annotations::annotation_context &context) {
        auto &state = context.as<crazy::examples::annotation_behavior::invocation>();
        if (state.prepared && context.index == 0 && state.page < minimum.value) {
            state.page = minimum.value;
        }
    }
};

#endif
