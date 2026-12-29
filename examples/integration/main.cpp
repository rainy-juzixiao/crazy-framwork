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
#include <examples/configuration/greeting_controller.hpp>
#include <examples/web/routing/path_variables_controller.hpp>
#include <examples/web/routing/users_controller.hpp>
#include <rainy/core/platform.hpp>

rain_fn main(int argc, char **argv) -> int {
    return crazy::web::application::run(argc, argv);
}
