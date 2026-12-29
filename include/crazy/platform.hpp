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
#ifndef CRAZY_PLATFORM_HPP
#define CRAZY_PLATFORM_HPP

#include <rainy/core/platform.hpp>

#if RAINY_USING_WINDOWS
#if defined(CRAZY_RUNTIME_EXPORTS)
#define CRAZY_RUNTIME_API __declspec(dllexport)
#else
#define CRAZY_RUNTIME_API __declspec(dllimport)
#endif
#elif RAINY_USING_WINDOWS
#define CRAZY_RUNTIME_API
#else
#define CRAZY_RUNTIME_API __attribute__((visibility("default")))
#endif

#endif
