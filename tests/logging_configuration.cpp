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
#include <rainy/core/platform.hpp>
#include <rainy/logging/tests/logging_support.hpp>

#include <crazy/configuration/environment.hpp>
#include <crazy/configuration/logging.hpp>
#include <crazy/crazy.hpp>
#include <rainy/logging/logging.hpp>

#if RAINY_USING_WINDOWS
#include <cwchar>
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>
#if RAINY_USING_MACOS
#include <crt_externs.h>
#endif
#endif
#include <rainy/foundation/concurrency/thread.hpp>

#include <chrono>
#include <cstdio>
#include <cstdlib>

using namespace logging_test;
using namespace crazy;

namespace {
    rain_fn quiet_options() -> logging_options {
        logging_options options;
        options.console_enabled = false;
        return options;
    }

    rain_fn count_byte(string_view text, char needle) noexcept -> std::size_t {
        std::size_t count = 0;
        for (const char ch: text) {
            if (ch == needle) {
                ++count;
            }
        }
        return count;
    }

    template <typename Action>
    rain_fn expect_logic_error(Action &&action, const char *needle) -> void {
        bool threw = false;
        try {
            action();
        } catch (const rainy::core::exceptions::logic::logic_error &error) {
            threw = true;
            const string message(error.what());
            require(contains(view(message), needle), "logic_error message contains the expected content");
        }
        require(threw, "expected a Rainy logic_error");
    }

    rain_fn local_environment_options() -> rainy::logging::logging_options {
        configuration::environment local;
        local.load_yaml(R"(logging:
  level:
    root: INFO
    crazy.lifetime: DEBUG
  console:
    enabled: false
)");
        return configuration::make_logging_options(local);
    }

    rain_fn test_defaults() -> void {
        configuration::environment empty;
        const auto options = configuration::make_logging_options(empty);
        require(options.root_level == level::info, "root defaults to INFO");
        require(options.console_enabled, "console defaults to enabled");
        require(options.console_threshold == level::trace, "console threshold defaults to TRACE");
        require(options.file_threshold == level::trace, "file threshold defaults to TRACE");
        require(options.file_name.empty(), "file logging defaults to disabled");
        require(equal(view(options.console_pattern), "%d [%t] %-5p %c - %m%n"), "default console pattern");
        require(equal(view(options.file_pattern), "%d [%t] %-5p %c - %m%n"), "default file pattern");
        require(options.max_file_size == 10ULL * 1024 * 1024, "default max file size");
        require(options.max_files == 5, "default history count");
        require(!options.asynchronous && options.queue_capacity == 4096, "logging is synchronous by default");
        require(options.overflow == overflow_policy::block, "default overflow policy is block");
        require(!options.console_json && !options.file_json, "structured JSON is opt-in");
        require(!options.category_lookup.empty(), "category lookup delegate is installed");
        require(!options.category_lookup(string_view{"anything"}).has_value(), "empty environment lookup returns an empty optional");
    }

    rain_fn test_adapter_maps_all_keys_and_cli_overrides() -> void {
        configuration::environment source;
        source.load_yaml(R"(logging:
  level:
    root: WARN
    crazy.web: DEBUG
  console:
    enabled: false
  threshold:
    console: DEBUG
    file: ERROR
  file:
    name: logs/app.log
    max-size: 12345
    max-history: 7
  pattern:
    console: "%m"
    file: "%p %m"
  async:
    enabled: true
    queue-capacity: 33
    overflow: drop_newest
  structured:
    format:
      console: json
      file: pattern
)");
        auto options = configuration::make_logging_options(source);
        require(options.root_level == level::warn, "root level parsed from YAML");
        require(!options.console_enabled, "console.enabled parsed from YAML");
        require(options.console_threshold == level::debug, "console threshold parsed from YAML");
        require(options.file_threshold == level::error, "file threshold parsed from YAML");
        require(equal(view(options.file_name), "logs/app.log"), "file.name parsed from YAML");
        require(options.max_file_size == 12345 && options.max_files == 7, "file size and history parsed");
        require(equal(view(options.console_pattern), "%m"), "console pattern parsed");
        require(equal(view(options.file_pattern), "%p %m"), "file pattern parsed");
        require(options.asynchronous && options.queue_capacity == 33, "async keys parsed");
        require(options.overflow == overflow_policy::drop_newest, "overflow parsed");
        require(options.console_json && !options.file_json, "structured format flags parsed into options");
        require(!options.category_lookup.empty(), "category lookup is installed");
        const auto web = options.category_lookup(string_view{"crazy.web"});
        require(web.has_value() && *web == level::debug, "category lookup returns exact configured category level");
        require(!options.category_lookup(string_view{"crazy.other"}).has_value(),
                "unconfigured exact category returns an empty optional");

        source.override_property("logging.level.root", "TRACE");
        const auto overridden = configuration::make_logging_options(source);
        require(overridden.root_level == level::trace, "CLI style override changes the root level");
        const auto still_debug = overridden.category_lookup(string_view{"crazy.web"});
        require(still_debug.has_value() && *still_debug == level::debug, "category override remains intact");
    }

    rain_fn test_category_inheritance_and_dynamic_levels() -> void {
        configuration::environment source;
        source.load_yaml(R"(logging:
  level:
    root: INFO
    crazy.web: DEBUG
  console:
    enabled: false
)");
        auto options = configuration::make_logging_options(source);
        logging_system system;
        system.configure(options);
        auto capture = make_shared<capture_appender>(make_pattern_formatter("%m"));
        system.add_appender(capture);
        system.start();

        const auto web = system.get_logger("crazy.web");
        const auto controller = system.get_logger("crazy.web.controller");
        const auto webhook = system.get_logger("crazy.webhook");
        const auto unrelated = system.get_logger("other.category");
        require(web.enabled(level::debug) && controller.enabled(level::debug),
                "child category inherits the nearest configured parent");
        require(!webhook.enabled(level::debug) && webhook.enabled(level::info),
                "crazy.webhook must not match the crazy.web configuration");
        require(!unrelated.enabled(level::debug) && unrelated.enabled(level::info), "unrelated categories inherit root INFO");
        require(system.effective_level("crazy.web.controller") == level::debug, "effective level reports inheritance");
        require(system.effective_level("crazy.webhook") == level::info, "effective level does not prefix-match");
        require(system.effective_level("other.category") == level::info, "root default effective level");

        controller.debug("from controller");
        webhook.debug("filtered webhook");
        require(capture->count() == 1, "only the inherited-enabled controller debug is emitted");
        require(equal(view(capture->snapshot()[0].message), "from controller"), "inherited debug message");

        system.set_level("crazy.web", level::warn);
        require(!controller.enabled(level::debug) && controller.enabled(level::warn),
                "explicit set_level overrides same-name configuration for existing loggers");
        require(web.enabled(level::warn) && !web.enabled(level::debug), "explicit same-name set_level replaces configured level");
        require(system.effective_level("crazy.web.controller") == level::warn, "nearer explicit parent wins over farther categories");
        require(system.effective_level("crazy.webhook") == level::info, "webhook boundary stays at root INFO");
        system.set_level("crazy.web", level::off);
        require(!controller.enabled(level::fatal), "OFF disables the category subtree");
        system.set_level("crazy.web", level::debug);
        require(controller.enabled(level::debug), "repeated set_level replaces the previous override");

        system.set_level("crazy.web.controller", level::error);
        require(controller.enabled(level::error) && !controller.enabled(level::warn),
                "explicit full-name level takes precedence over an explicit parent");
        require(web.enabled(level::debug), "setting a child level does not alter the parent pseudo-category");
        system.shutdown();

        logging_options near_options = configuration::make_logging_options(source);
        // A fresh adapter copy: wildcard-style parent configuration is nearer
        // than an explicit level set on a farther ancestor.
        configuration::environment near_source;
        near_source.load_yaml(R"(logging:
  level:
    root: INFO
    crazy.web: DEBUG
  console:
    enabled: false
)");
        logging_system near_system;
        near_system.configure(configuration::make_logging_options(near_source));
        near_system.set_level("crazy", level::error);
        require(near_system.effective_level("crazy.web.controller") == level::debug,
                "nearer configured category is preferred over a farther explicit level");
        require(near_system.effective_level("crazy.other") == level::error,
                "farther explicit level applies where no nearer category exists");
        near_system.shutdown();
        (void) near_options;
    }

    rain_fn test_owned_environment_lifetime() -> void {
        auto options = local_environment_options();
        // The local environment is gone; the lookup must use its owned copy.
        logging_system system;
        system.configure(options);
        auto capture = make_shared<capture_appender>();
        system.add_appender(capture);
        system.start();
        const auto log = system.get_logger("crazy.lifetime.controller");
        require(log.enabled(level::debug), "category lookup keeps working after the source environment dies");
        log.debug("lifetime {}", 1);
        system.flush();
        require(capture->count() == 1, "lookup-owned environment delivers the enabled event");
        system.shutdown();
    }

    rain_fn test_invalid_configuration_diagnostics() -> void {
        {
            configuration::environment source;
            source.load_yaml("logging:\n  level:\n    root: NOPE\n");
            expect_logic_error([&] { (void) configuration::make_logging_options(source); }, "Invalid logging level");
        }
        {
            configuration::environment source;
            source.load_yaml("logging:\n  console:\n    enabled: maybe\n");
            expect_logic_error([&] { (void) configuration::make_logging_options(source); }, "logging.console.enabled");
        }
        {
            configuration::environment source;
            source.load_yaml("logging:\n  async:\n    queue-capacity: many\n");
            expect_logic_error([&] { (void) configuration::make_logging_options(source); }, "logging.async.queue-capacity");
        }
        {
            configuration::environment source;
            source.load_yaml("logging:\n  async:\n    overflow: sometimes\n");
            expect_logic_error([&] { (void) configuration::make_logging_options(source); }, "logging.async.overflow");
        }
        {
            configuration::environment source;
            source.load_yaml("logging:\n  structured:\n    format:\n      console: xml\n");
            expect_logic_error([&] { (void) configuration::make_logging_options(source); }, "Unsupported structured logging format");
        }
        {
            configuration::environment source;
            source.load_yaml("logging:\n  pattern:\n    console: \"%q\"\n");
            logging_options options = configuration::make_logging_options(source);
            logging_system system;
            expect_logic_error([&] { system.configure(options); }, "Unsupported logging pattern directive");
        }
        {
            configuration::environment source;
            source.load_yaml(R"(logging:
  async:
    enabled: true
    queue-capacity: 0
  console:
    enabled: false
)");
            logging_options options = configuration::make_logging_options(source);
            logging_system system;
            expect_logic_error([&] { system.configure(options); }, "queue-capacity");
        }
        {
            configuration::environment source;
            source.load_yaml(R"(logging:
  level:
    crazy.bad: NOPE
  console:
    enabled: false
)");
            logging_options options = configuration::make_logging_options(source);
            logging_system system;
            system.configure(quiet_options());
            auto capture = make_shared<capture_appender>();
            system.add_appender(capture);
            const auto log = system.get_logger("crazy.bad.controller");
            log.info("before bad configure");
            require(capture->count() == 1, "previous configuration works before invalid configure");
            expect_logic_error([&] { system.configure(options); }, "Invalid logging level");
            log.info("after failed configure");
            require(capture->count() == 2, "failed configure leaves the previous safe configuration and thresholds intact");
            require(system.statistics().accepted == 2, "previous system remains functional after failed configure");
        }
        {
            configuration::environment source;
            source.load_yaml("logging:\n  pattern:\n    console: \"%\"\n");
            logging_options invalid = configuration::make_logging_options(source);
            logging_system system;
            system.configure(quiet_options());
            auto capture = make_shared<capture_appender>();
            system.add_appender(capture);
            const auto log = system.get_logger("rollback.pattern");
            log.info("working");
            expect_logic_error([&] { system.configure(invalid); }, "Incomplete logging pattern directive");
            log.info("still working");
            require(capture->count() == 2, "invalid pattern configure keeps the prior logger and appenders");
        }
    }

    rain_fn test_json_file_option() -> void {
        const string directory = make_temp_directory("crazy_json");
        const string file_name = join_path(directory, "crazy.jsonl");
        configuration::environment source;
        source.load_yaml(R"(logging:
  level:
    root: TRACE
  console:
    enabled: false
  structured:
    format:
      file: json
)");
        source.override_property("logging.file.name", view(file_name));
        logging_options options = configuration::make_logging_options(source);
        require(options.file_json && !options.console_json, "adapter selects JSON for the file sink only");
        logging_system system;
        system.configure(options);
        system.start();
        const auto log = system.get_logger("crazy.json");
        log.info("json \"quoted\"\nline {}", 42);
        system.flush();
        system.shutdown();
        const string content = read_text_file(file_name);
        const auto text = view(content);
        require(contains(text, "\"message\":\"json \\\"quoted\\\"\\nline 42\""), "file JSON output escapes the message");
        require(contains(text, "\"category\":\"crazy.json\"") && count_byte(text, '\n') == 1,
                "file JSON output is one JSON Lines record");
        cleanup_directory(directory);
    }

    rain_fn test_async_configuration_adapter() -> void {
        configuration::environment source;
        source.load_yaml(R"(logging:
  level:
    root: DEBUG
  console:
    enabled: false
  async:
    enabled: true
    queue-capacity: 16
    overflow: drop_newest
)");
        logging_options options = configuration::make_logging_options(source);
        require(options.asynchronous && options.queue_capacity == 16, "async adapter values");
        logging_system system;
        system.configure(options);
        auto capture = make_shared<capture_appender>();
        system.add_appender(capture);
        system.start();
        const auto log = system.get_logger("crazy.async");
        log.debug("async adapter {}", 7);
        system.flush();
        require(capture->count() == 1, "Crazy-configured async logger delivers through Rainy queue");
        require(system.statistics().accepted == 1, "async statistics accepted");
        system.shutdown();
    }

#if RAINY_USING_WINDOWS
    struct hello_process {
        PROCESS_INFORMATION info{};
        bool active{false};
        DWORD exit_code_value{0};
        wchar_t out_path[1024]{};
        wchar_t err_path[1024]{};

        ~hello_process() {
            terminate();
            DeleteFileW(out_path);
            DeleteFileW(err_path);
        }

        rain_fn terminate() noexcept -> void {
            if (active) {
                TerminateProcess(info.hProcess, 0);
                WaitForSingleObject(info.hProcess, 5000);
                active = false;
            }
            if (info.hThread != nullptr) {
                CloseHandle(info.hThread);
                info.hThread = nullptr;
            }
            if (info.hProcess != nullptr) {
                CloseHandle(info.hProcess);
                info.hProcess = nullptr;
            }
        }

        rain_fn wait_exit(unsigned long timeout_ms) -> bool {
            if (!active) {
                return true;
            }
            if (WaitForSingleObject(info.hProcess, timeout_ms) != WAIT_OBJECT_0) {
                return false;
            }
            DWORD code = 0;
            GetExitCodeProcess(info.hProcess, &code);
            exit_code_value = code;
            active = false;
            return true;
        }
    };

    rain_fn module_directory(wchar_t *buffer, std::size_t count) -> void {
        const DWORD length = GetModuleFileNameW(nullptr, buffer, static_cast<DWORD>(count));
        require(length > 0 && length + 1 < count, "GetModuleFileNameW failed");
        wchar_t *last = std::wcsrchr(buffer, L'\\');
        require(last != nullptr, "module path has a directory");
        *last = L'\0';
    }

    unsigned int temp_sequence = 0;

    rain_fn temp_file_path(wchar_t *buffer, std::size_t count, const wchar_t *tag) -> void {
        wchar_t directory[MAX_PATH + 1]{};
        const DWORD length = GetTempPathW(MAX_PATH, directory);
        require(length > 0 && length < MAX_PATH, "GetTempPathW failed");
        ++temp_sequence;
        swprintf_s(buffer, count, L"%srainy_logging_crazy_%lu_%llu_%llu_%ls.txt", directory,
                   static_cast<unsigned long>(GetCurrentProcessId()), static_cast<unsigned long long>(GetTickCount64()),
                   static_cast<unsigned long long>(temp_sequence), tag);
    }

    rain_fn read_process_file(const wchar_t *path) -> rainy::core::text::string {
        HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            return {};
        }
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(file, &size) || size.QuadPart <= 0) {
            CloseHandle(file);
            return {};
        }
        string result;
        result.resize(static_cast<std::size_t>(size.QuadPart));
        DWORD total = 0;
        while (total < static_cast<DWORD>(size.QuadPart)) {
            DWORD received = 0;
            if (!ReadFile(file, result.data() + total, static_cast<DWORD>(size.QuadPart) - total, &received, nullptr) ||
                received == 0) {
                break;
            }
            total += received;
        }
        CloseHandle(file);
        result.resize(total);
        return result;
    }

    rain_fn start_hello(const char *argument, hello_process &child, const char *extra = nullptr) -> bool {
        wchar_t directory[1024]{};
        module_directory(directory, std::size(directory));
        wchar_t executable[2048]{};
        swprintf_s(executable, L"%s\\crazy_hello.exe", directory);
        if (GetFileAttributesW(executable) == INVALID_FILE_ATTRIBUTES) {
            std::fprintf(stderr, "crazy_hello.exe not found next to the test executable\n");
            return false;
        }
        wchar_t command_line[4096]{};
        swprintf_s(command_line, L"\"%s\" %hs %hs", executable, argument, extra ? extra : "");
        temp_file_path(child.out_path, std::size(child.out_path), L"out");
        temp_file_path(child.err_path, std::size(child.err_path), L"err");

        SECURITY_ATTRIBUTES security{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        HANDLE out = CreateFileW(child.out_path, GENERIC_WRITE | GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &security,
                                 CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        HANDLE err = CreateFileW(child.err_path, GENERIC_WRITE | GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &security,
                                 CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        HANDLE in = CreateFileW(L"NUL", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, &security, OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
        if (out == INVALID_HANDLE_VALUE || err == INVALID_HANDLE_VALUE || in == INVALID_HANDLE_VALUE) {
            if (out != INVALID_HANDLE_VALUE) {
                CloseHandle(out);
            }
            if (err != INVALID_HANDLE_VALUE) {
                CloseHandle(err);
            }
            if (in != INVALID_HANDLE_VALUE) {
                CloseHandle(in);
            }
            return false;
        }
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdInput = in;
        startup.hStdOutput = out;
        startup.hStdError = err;
        const BOOL created = CreateProcessW(executable, command_line, nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, directory,
                                            &startup, &child.info);
        CloseHandle(out);
        CloseHandle(err);
        CloseHandle(in);
        if (!created) {
            return false;
        }
        child.active = true;
        return true;
    }

#else
    // Rainy's process API does not yet provide redirected stdio or timed waits.
    // Use POSIX spawn only in this integration test, without a shell.
    struct hello_process {
        pid_t pid{-1};
        int exit_code_value{-1};
        string directory;
        string out_path;
        string err_path;

        ~hello_process() {
            terminate();
            if (!directory.empty()) {
                cleanup_directory(directory);
            }
        }

        rain_fn terminate() noexcept -> void {
            if (pid > 0) {
                static_cast<void>(kill(pid, SIGKILL));
                int status = 0;
                while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
                }
                pid = -1;
            }
        }

        rain_fn wait_exit(unsigned long timeout_ms) -> bool {
            if (pid <= 0) {
                return true;
            }
            const auto start = monotonic_ms();
            for (;;) {
                int status = 0;
                const auto result = waitpid(pid, &status, WNOHANG);
                if (result == pid) {
                    pid = -1;
                    exit_code_value = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
                    return true;
                }
                if (result < 0 && errno != EINTR) {
                    if (errno == ECHILD) {
                        pid = -1;
                    }
                    return false;
                }
                if (monotonic_ms() - start >= timeout_ms) {
                    return false;
                }
                rainy::foundation::concurrency::thread::sleep_for(20);
            }
        }
    };

    rain_fn read_process_file(const string &path) -> string {
        return file_exists(path) ? read_text_file(path) : string{};
    }

    rain_fn start_hello(const char *argument, hello_process &child, const char *extra = nullptr) -> bool {
        child.directory = make_temp_directory("crazy_process");
        child.out_path = join_path(child.directory, "stdout.txt");
        child.err_path = join_path(child.directory, "stderr.txt");
        posix_spawn_file_actions_t actions;
        if (posix_spawn_file_actions_init(&actions) != 0) {
            return false;
        }
        const char *executable = CRAZY_TEST_HELLO_PATH;
        char *argv[]{const_cast<char *>(executable), const_cast<char *>(argument), const_cast<char *>(extra), nullptr};
        int result = posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
        if (result == 0) {
            result =
                posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, child.out_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        }
        if (result == 0) {
            result =
                posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, child.err_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        }
        pid_t pid = -1;
        if (result == 0) {
#if RAINY_USING_MACOS
            result = posix_spawn(&pid, executable, &actions, nullptr, argv, *_NSGetEnviron());
#else
            result = posix_spawn(&pid, executable, &actions, nullptr, argv, environ);
#endif
        }
        posix_spawn_file_actions_destroy(&actions);
        if (result != 0) {
            return false;
        }
        child.pid = pid;
        return true;
    }
#endif

    template <typename Path>
    rain_fn wait_for_file_text(const Path &path, const char *needle, unsigned long timeout_ms) -> bool {
        const auto start = monotonic_ms();
        for (;;) {
            const auto content = read_process_file(path);
            if (contains(view(content), needle)) {
                return true;
            }
            if (monotonic_ms() - start >= timeout_ms) {
                return false;
            }
            rainy::foundation::concurrency::thread::sleep_for(20);
        }
    }

    rain_fn parse_http_port(string_view text, unsigned int &port) noexcept -> bool {
        const string_view marker{"http://127.0.0.1:"};
        const auto position = text.find(marker);
        if (position == string_view::npos) {
            return false;
        }
        std::size_t index = position + marker.size();
        unsigned int value = 0;
        bool any = false;
        while (index < text.size() && text[index] >= '0' && text[index] <= '9') {
            value = value * 10U + static_cast<unsigned int>(text[index] - '0');
            any = true;
            ++index;
        }
        if (!any) {
            return false;
        }
        port = value;
        return true;
    }

    rain_fn test_web_bootstrap_logging() -> void {
        hello_process first;
        require(start_hello("--server.port=0", first), "start crazy_hello on an ephemeral port");
        const bool first_ready = wait_for_file_text(first.out_path, "Crazy is listening on http://127.0.0.1:", 8000);
        if (!first_ready) {
            const string out = read_process_file(first.out_path);
            const string err = read_process_file(first.err_path);
            first.terminate();
            std::fprintf(stderr, "hello stdout: %.*s\nhello stderr: %.*s\n", static_cast<int>(out.size()), out.c_str(),
                         static_cast<int>(err.size()), err.c_str());
            require(false, "crazy_hello logged its successful startup");
        }
        const string first_output = read_process_file(first.out_path);
        unsigned int port = 0;
        const bool parsed = parse_http_port(view(first_output), port);
        const bool has_debug_without_override = contains(view(first_output), "DEBUG");
        if (!parsed || port == 0 || has_debug_without_override || !contains(view(first_output), "Crazy is listening")) {
            first.terminate();
            require(false, "default startup logs INFO and hides DEBUG");
        }

        const auto arguments = rainy::core::text::format("--server.port={}", port);
        hello_process second;
        const bool started_second = start_hello(arguments.c_str(), second);
        if (!started_second) {
            first.terminate();
            require(false, "start second crazy_hello on the occupied port");
        }
        const bool second_exited = second.wait_exit(8000);
        const string second_error = read_process_file(second.err_path);
        const string second_output = read_process_file(second.out_path);
        const auto second_code = second.exit_code_value;
        first.terminate();
        if (!second_exited) {
            second.terminate();
            require(false, "bind failure process exits promptly");
        }
        require(second_code == 1, "bind failure exits with status 1");
        require(contains(view(second_error), "Failed to bind HTTP server") ||
                    contains(view(second_output), "Failed to bind HTTP server"),
                "bind failure is emitted through the logger");
        require(contains(view(second_error), "ERROR") || contains(view(second_output), "ERROR"),
                "bind failure uses the ERROR severity on stderr");

        hello_process third;
        const bool started_third = start_hello("--server.port=0", third, "--logging.level.root=DEBUG");
        if (!started_third) {
            require(false, "start crazy_hello with CLI root level override");
        }
        const bool third_ready = wait_for_file_text(third.out_path, "Crazy is listening", 8000);
        if (!third_ready) {
            third.terminate();
            require(false, "override hello logs successful startup");
        }
        rainy::foundation::concurrency::thread::sleep_for(50);
        const string third_output = read_process_file(third.out_path);
        third.terminate();
        require(contains(view(third_output), "DEBUG"), "CLI --logging.level.root=DEBUG enables DEBUG output");
        require(contains(view(third_output), "Crazy is listening"), "override hello still listens");
    }

    struct logging_runner : crazy::component<logging_runner> {
        rain_fn run() -> void {
            const auto log = rainy::logging::get_logger("crazy.nonweb.runner");
            log.info("Non-Web bootstrap runner executed {}", 1);
        }
    };

    rain_fn test_non_web_bootstrap() -> void {
        const int result = crazy::application::run<logging_runner>([](auto &) {});
        require(result == 0, "non-Web application::run still succeeds with unchanged signature");
        const auto stats = rainy::logging::logging_system::instance().statistics();
        require(stats.accepted >= 1, "non-Web bootstrap emitted through the Rainy logging system");
    }
    rain_fn test_example_application_yaml() -> void {
        const string yaml = read_text_file(string(CRAZY_TEST_SOURCE_DIR "/examples/configuration/application.yml"));
        configuration::environment source;
        source.load_yaml(string_view{yaml.data(), yaml.size()});
        const auto options = configuration::make_logging_options(source);
        require(options.root_level == level::info, "example YAML keeps root level INFO");
        require(options.console_enabled, "example YAML keeps console logging enabled");
        require(options.file_name.empty(), "example YAML keeps file logging disabled");
        require(!options.asynchronous, "example YAML keeps logging synchronous");
        require(options.queue_capacity == 4096, "example YAML keeps queue capacity 4096");
        require(options.overflow == overflow_policy::block, "example YAML keeps block overflow policy");
        require(options.max_file_size == 10485760ULL && options.max_files == 5, "example YAML keeps file policy defaults");
        require(options.console_threshold == level::trace && options.file_threshold == level::trace,
                "example YAML keeps thresholds TRACE");
        require(!options.console_json && !options.file_json, "example YAML uses pattern formatting");
    }
}

rain_fn main() -> int {
    test_defaults();
    test_adapter_maps_all_keys_and_cli_overrides();
    test_category_inheritance_and_dynamic_levels();
    test_owned_environment_lifetime();
    test_invalid_configuration_diagnostics();
    test_json_file_option();
    test_async_configuration_adapter();
    test_example_application_yaml();
    test_web_bootstrap_logging();
    test_non_web_bootstrap();
    std::printf("crazy logging configuration tests passed\n");
    return 0;
}
