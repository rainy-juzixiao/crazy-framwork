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
#include <crazy/configuration/environment.hpp>
#include <crazy/runtime/modules.hpp>
#include <rainy/core/collections/vector.hpp>
#include <rainy/core/text/format.hpp>
#include <rainy/foundation/io/filesystem.hpp>
#include <rainy/foundation/os/module_context.hpp>
#if RAINY_USING_WINDOWS
#include <windows.h>
#elif RAINY_USING_MACOS
#include <mach-o/dyld.h>
#endif

namespace crazy::runtime::implements {
    namespace fs = rainy::foundation::io::filesystem;
    using configuration::string;
    using configuration::string_view;
    using rainy::foundation::dynamic_library::module_context;

    struct loaded_module {
        fs::path path;
        module_context context;
    };

    rain_fn modules() -> rainy::core::collections::vector<loaded_module> & {
        // Modules contain registered factories, payload destructors and handlers.
        // Pin handles until process exit rather than unloading before registry destruction.
        static auto *const entries = new rainy::core::collections::vector<loaded_module>;
        return *entries;
    }

    rain_fn executable_directory() -> fs::path {
#if RAINY_USING_WINDOWS
        rainy::core::text::wstring buffer;
        buffer.resize(32768);
        const auto length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (!length || length >= buffer.size()) {
            configuration::configuration_error("Cannot determine executable directory for modules.");
        }
        buffer.resize(length);
        return fs::path{buffer}.parent_path();
#elif RAINY_USING_MACOS
        std::uint32_t size = 1024;
        string buffer;
        buffer.resize(size);
        if (_NSGetExecutablePath(buffer.data(), &size) != 0) {
            buffer.resize(size);
            if (_NSGetExecutablePath(buffer.data(), &size) != 0) {
                configuration::configuration_error("Cannot determine executable directory for modules.");
            }
        }
        std::error_code error;
        const auto executable = fs::canonical(fs::path{buffer.c_str()}, error);
        if (error || executable.empty()) {
            configuration::configuration_error("Cannot resolve executable directory for modules.");
        }
        return executable.parent_path();
#else
        std::error_code error;
        const auto executable = fs::read_symlink(fs::path{"/proc/self/exe"}, error);
        if (error || executable.empty()) {
            configuration::configuration_error("Cannot determine executable directory for modules.");
        }
        return executable.parent_path();
#endif
    }

    RAINY_NORETURN rain_fn fail_module(const char *message, const fs::path &path) -> void {
        const auto text = rainy::core::text::format("{}: {}", message, path.string());
        configuration::configuration_error(text.c_str());
    }

    rain_fn load_one(const fs::path &path) -> void {
        auto &entries = modules();
        for (const auto &entry: entries) {
            if (entry.path == path) {
                return;
            }
        }
        const auto file = path.string();
        // Allocate the entry before loading: no exception afterwards may unload a registered module.
        entries.emplace_back(loaded_module{path, {}});
        if (!entries.back().context.load(string_view{file.data(), file.size()})) {
            entries.pop_back();
            fail_module("Failed to load Crazy module", path);
        }
    }
}

namespace crazy::runtime {
    rain_fn load_modules(const configuration::environment &source) -> void {
        if (!source.get<bool>("crazy.modules.enabled", true)) {
            return;
        }
        namespace fs = rainy::foundation::io::filesystem;
        const auto configured = source.find("crazy.modules.directory");
        const auto directory_name = source.get<configuration::string>("crazy.modules.directory", "modules");
        if (directory_name.empty()) {
            configuration::configuration_error("Crazy module directory must not be empty.");
        }
        fs::path directory{directory_name};
        if (!directory.is_absolute()) {
            directory = implements::executable_directory() / directory;
        }
        std::error_code error;
        if (!fs::exists(directory, error)) {
            if (!configured && (!error || error == std::errc::no_such_file_or_directory)) {
                return;
            }
            implements::fail_module("Crazy module directory not found", directory);
        }
        if (!fs::is_directory(directory, error) || error) {
            implements::fail_module("Invalid Crazy module directory", directory);
        }
        const auto root = fs::canonical(directory, error);
        if (error || root.empty()) {
            implements::fail_module("Cannot resolve Crazy module directory", directory);
        }
        rainy::core::collections::vector<fs::path> candidates;
        fs::directory_iterator iter(root, error), end;
        for (; !error && iter != end; iter.increment(error)) {
#if RAINY_USING_WINDOWS
            constexpr const char *suffix = ".dll";
#elif RAINY_USING_MACOS
            constexpr const char *suffix = ".dylib";
#else
            constexpr const char *suffix = ".so";
#endif
            if (iter->path().extension().string() != suffix || !iter->is_regular_file(error)) {
                continue;
            }
            const auto path = fs::canonical(iter->path(), error);
            if (error || path.parent_path() != root) {
                implements::fail_module("Module resolves outside the deployment directory", iter->path());
            }
            candidates.emplace_back(path);
        }
        if (error) {
            implements::fail_module("Cannot enumerate Crazy modules", root);
        }
        // Deterministic loading; typically only a handful of local modules.
        for (decltype(candidates.size()) i = 1; i < candidates.size(); ++i) {
            for (auto j = i; j > 0 && candidates[j].string() < candidates[j - 1].string(); --j) {
                candidates[j].swap(candidates[j - 1]);
            }
        }
        for (const auto &candidate: candidates) {
            implements::load_one(candidate);
        }
    }
}
