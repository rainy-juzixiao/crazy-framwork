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

#include <rainy/logging/implements.hpp>
#include <rainy/logging/implements/file_io.hpp>

#include <rainy/core/layer.hpp>
#include <rainy/foundation/io/filesystem/random_access_file.hpp>
#include <system_error>

using namespace logging_test;

namespace {
    rain_fn quiet_options() -> logging_options {
        logging_options options;
        options.console_enabled = false;
        return options;
    }

    rain_fn make_record(const char *message, level severity = level::info) -> log_record {
        log_record record;
        record.severity = severity;
        record.unix_time_ms = 1700000000123LL;
        record.thread_id = 7;
        record.category = "unit.category";
        record.message = string(message);
        return record;
    }

    rain_fn require_logic_error(void (*action)(), const char *message) -> void {
        bool threw = false;
        try {
            action();
        } catch (const rainy::core::exceptions::logic::logic_error &) {
            threw = true;
        }
        require(threw, message);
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

    rain_fn valid_utf8(string_view text) noexcept -> bool {
        const auto *data = reinterpret_cast<const unsigned char *>(text.data());
        std::size_t i = 0;
        while (i < text.size()) {
            const unsigned char byte = data[i];
            std::size_t length = 0;
            if (byte < 0x80) {
                ++i;
                continue;
            }
            if (byte >= 0xC2 && byte <= 0xDF) {
                length = 2;
            } else if (byte >= 0xE0 && byte <= 0xEF) {
                length = 3;
            } else if (byte >= 0xF0 && byte <= 0xF4) {
                length = 4;
            } else {
                return false;
            }
            if (i + length > text.size()) {
                return false;
            }
            for (std::size_t k = 1; k < length; ++k) {
                if ((data[i + k] & 0xC0) != 0x80) {
                    return false;
                }
            }
            i += length;
        }
        return true;
    }

    rain_fn test_levels() -> void {
        require(equal(level_name(level::trace), "TRACE"), "level_name(trace)");
        require(equal(level_name(level::debug), "DEBUG"), "level_name(debug)");
        require(equal(level_name(level::info), "INFO"), "level_name(info)");
        require(equal(level_name(level::warn), "WARN"), "level_name(warn)");
        require(equal(level_name(level::error), "ERROR"), "level_name(error)");
        require(equal(level_name(level::fatal), "FATAL"), "level_name(fatal)");
        require(equal(level_name(level::off), "OFF"), "level_name(off)");

        level parsed = level::info;
        require(try_parse_level("DEBUG", parsed) && parsed == level::debug, "parse uppercase DEBUG");
        require(try_parse_level("WaRn", parsed) && parsed == level::warn, "parse mixed-case WaRn");
        require(try_parse_level("off", parsed) && parsed == level::off, "parse lower-case off");
        level unchanged = level::error;
        require(!try_parse_level("verbose", unchanged) && unchanged == level::error,
                "invalid level name returns false without changing out");
        require(!try_parse_level("", unchanged) && unchanged == level::error, "empty level name rejected");
        require(!try_parse_level("info ", unchanged) && unchanged == level::error, "level name with trailing whitespace rejected");
    }

    rain_fn test_pattern_formatter() -> void {
        auto formatter = make_pattern_formatter("%d|%t|%p|%c|%m|%n|%%|%f|%l|%M");
        log_record record = make_record("hello");
        record.severity = level::warn;
        record.unix_time_ms = 1700000000123LL;
        record.file = "a.cpp";
        record.line = 42;
        record.function = "fn";
        const string formatted = formatter->format(record);
        string expected = "2023-11-14T22:13:20.123Z|7|WARN|unit.category|hello|";
        expected.push_back('\n');
        expected += "|%|a.cpp|42|fn";
        require(equal(view(formatted), view(expected)), "pattern output with all directives");

        auto epoch = make_pattern_formatter("%d");
        record.unix_time_ms = 0;
        require(equal(view(epoch->format(record)), "1970-01-01T00:00:00.000Z"), "UTC epoch timestamp");

        auto widths = make_pattern_formatter("%-5p|%5p|%-6p|");
        record.severity = level::info;
        require(equal(view(widths->format(record)), "INFO | INFO|INFO  |"), "pattern minimum widths and alignment");

        auto literal = make_pattern_formatter("%m");
        record.message = "a {} b {0} %d";
        require(equal(view(literal->format(record)), "a {} b {0} %d"), "literal braces and percent remain literal");

        auto escaped = make_pattern_formatter("%m%n");
        record.message = "line1\nline2\r\t\x01"
                         "end";
        const string escaped_text = escaped->format(record);
        require(contains(view(escaped_text), "line1\\nline2\\r\\t\\x01end"), "pattern escapes newlines and control characters");
        require(count_byte(view(escaped_text), '\n') == 1, "escaped message stays on one physical line");
    }

    rain_fn test_json_formatter() -> void {
        auto formatter = make_json_formatter();
        log_record record;
        record.severity = level::error;
        record.unix_time_ms = 1700000000123LL;
        record.thread_id = 9;
        record.category = "cat\"x";
        record.message = "m\"\\\n\t\x01";
        record.message.push_back(static_cast<char>(0xFF));
        record.message += "end";
        record.file = "f\\p";
        record.line = 12;
        record.function = "fun";
        const string line = formatter->format(record);
        const auto text = view(line);
        require(!text.empty() && text.back() == '\n', "JSON Lines record ends with newline");
        require(count_byte(text, '\n') == 1, "JSON record contains no raw newline");
        require(text.front() == '{' && text[text.size() - 2] == '}', "JSON record is one object");
        require(contains(text, "\"level\":\"ERROR\""), "JSON level field");
        require(contains(text, "\"timestamp\":\"2023-11-14T22:13:20.123Z\""), "JSON ISO timestamp");
        require(contains(text, "\"line\":12"), "JSON line field");
        string escaped_message;
        escaped_message += "m";
        escaped_message += "\\\"";
        escaped_message += "\\\\";
        escaped_message += "\\n";
        escaped_message += "\\t";
        escaped_message += "\\u0001";
        escaped_message += "\\ufffd";
        escaped_message += "end";
        require(contains(text, view(escaped_message)), "JSON escapes quotes, slashes, controls and invalid UTF-8");
        string escaped_category;
        escaped_category += "cat";
        escaped_category += "\\\"";
        escaped_category += "x";
        require(contains(text, view(escaped_category)), "JSON escapes category");
        require(contains(text, "f\\\\p"), "JSON escapes file backslash");
        require(valid_utf8(text), "JSON output is valid UTF-8");
        for (const char ch: text) {
            require(static_cast<unsigned char>(ch) >= 0x20 || ch == '\n', "JSON output contains no raw control bytes");
        }
    }

    rain_fn invalid_pattern_unknown() -> void {
        (void) make_pattern_formatter("%q");
    }

    rain_fn invalid_pattern_trailing() -> void {
        (void) make_pattern_formatter("abc%");
    }

    rain_fn invalid_pattern_width() -> void {
        (void) make_pattern_formatter("%-5");
    }

    rain_fn invalid_pattern_width_on_newline() -> void {
        (void) make_pattern_formatter("%5n");
    }

    rain_fn test_invalid_patterns() -> void {
        require_logic_error(&invalid_pattern_unknown, "%q must fail during pattern compilation");
        require_logic_error(&invalid_pattern_trailing, "trailing % must fail during pattern compilation");
        require_logic_error(&invalid_pattern_width, "incomplete width directive must fail");
        require_logic_error(&invalid_pattern_width_on_newline, "width on %n must fail");
    }

    rain_fn test_logger_and_custom_appender() -> void {
        logging_system system;
        system.configure(quiet_options());
        auto counting = make_shared<counting_formatter>(make_pattern_formatter("%m"));
        auto capture = make_shared<capture_appender>(counting);
        system.add_appender(capture);
        system.start();
        const auto log = system.get_logger("unit.basic");
        require(equal(log.name(), "unit.basic"), "logger name");
        require(equal(log.name(), "unit.basic"), "logger name is stable");
        const auto copy = log;
        require(equal(copy.name(), "unit.basic"), "copied logger shares the category name");

        log.info("number {} and {{literal}}", 42);
        log.write(level::info, "raw {} string");
        log.warn("escape\nnext");
        copy.error("copy {}", 7);

        const auto records = capture->snapshot();
        require(records.size() == 4, "capture appender receives all events");
        require(equal(view(records[0].message), "number 42 and {literal}"), "Rainy argument formatting runs once");
        require(equal(view(records[1].message), "raw {} string"), "write does not interpret format braces");
        require(equal(view(records[2].message), "escape\nnext"), "owned record keeps the original message");
        require(equal(view(records[3].message), "copy 7"), "logger copies share state");
        require(records[0].severity == level::info && records[3].severity == level::error, "record severity");
        require(equal(view(records[0].category), "unit.basic"), "record category");
        require(records[0].unix_time_ms > 0, "record has wall-clock milliseconds");
        require(records[0].thread_id == rainy::core::layer::get_thread_id(), "record thread id");
        require(records[0].message.data() != nullptr, "record owns its message");

        const auto lines = capture->line_snapshot();
        require(lines.size() == 4, "formatter called once per emitted record");
        require(count_byte(view(lines[2]), '\n') == 0, "pattern formatter escapes newline in single-line output");
        require(contains(view(lines[2]), "escape\\nnext"), "pattern formatter contains escaped newline text");

        const auto statistics = system.statistics();
        require(statistics.accepted == 4 && statistics.dropped == 0, "accepted counts emitted events");
        require(statistics.format_errors == 0 && statistics.appender_errors == 0, "no errors for valid logs");

        const auto where = source_location::current();
        log.log_at(level::info, where, "located {}", 7);
        log.write(level::warn, "located raw", where);
        const auto located = capture->snapshot();
        require(located.size() == 6, "located events reach the appender");
        for (const auto &record: {located[4], located[5]}) {
            require(equal(view(record.file), where.file_name()), "explicit source location file");
            require(equal(view(record.function), where.function_name()), "explicit source location function");
            require(record.line == where.line(), "explicit source location line");
        }
        require(where.line() != 0, "source_location::current provides a line number");
    }

    rain_fn test_invalid_category_lookup_keeps_configuration() -> void {
        logging_system system;
        logging_options options;
        options.console_enabled = false;
        options.root_level = level::debug;
        system.configure(options);
        const auto logger = system.get_logger("category.validation");
        options.category_lookup = [](string_view) -> rainy::core::container::optional<level> {
            return rainy::core::container::optional<level>{static_cast<level>(255)};
        };
        bool rejected = false;
        try {
            system.configure(options);
        } catch (const rainy::core::exceptions::logic::logic_error &) {
            rejected = true;
        }
        require(rejected, "invalid level from a typed category lookup is rejected");
        require(logger.enabled(level::debug) && system.effective_level("category.validation") == level::debug,
                "rejected category configuration preserves the previous threshold");
    }

    rain_fn test_disabled_fast_path_and_dynamic_level() -> void {
        logging_system system;
        logging_options options = quiet_options();
        options.root_level = level::info;
        system.configure(options);
        auto counting = make_shared<counting_formatter>(make_pattern_formatter("%m"));
        auto capture = make_shared<capture_appender>(counting);
        system.add_appender(capture);
        const auto log = system.get_logger("unit.disabled");
        require(log.enabled(level::info) && !log.enabled(level::debug) && !log.enabled(level::off),
                "enabled reflects level filtering and OFF");

        log.debug("debug {}", 1);
        log.trace("trace {}", 2);
        log.trace("trace raw");
        log.debug("debug raw");
        log.info("visible {}", 3);

        require(counting->calls_.load() == 1, "disabled logs never invoke the formatter");
        require(capture->count() == 1, "disabled logs never reach the appender");
        require(system.statistics().accepted == 1, "disabled logs are not counted as accepted");
        require(system.statistics().dropped == 0, "filtered logs are not counted as dropped");

        system.set_level("unit.disabled", level::debug);
        require(log.enabled(level::debug), "set_level updates an existing logger immediately");
        log.debug("now visible {}", 4);
        require(counting->calls_.load() == 2, "newly enabled level formats once");
        require(capture->count() == 2, "newly enabled level is delivered");

        system.set_level("unit.disabled", level::off);
        require(!log.enabled(level::error) && !log.enabled(level::fatal), "OFF disables every severity");
        log.fatal("suppressed");
        require(capture->count() == 2, "OFF emits nothing");

        system.set_level("unit.disabled", level::info);
        system.set_level("unit.disabled", level::warn);
        log.info("still suppressed");
        log.warn("warn visible");
        const auto records = capture->snapshot();
        require(records.size() == 3 && equal(view(records.back().message), "warn visible"),
                "repeated set_level replaces the earlier explicit threshold");
    }

    rain_fn test_console_threshold() -> void {
        auto counting = make_shared<counting_formatter>(make_pattern_formatter(""));
        auto console = make_console_appender(counting, level::warn);
        log_record record = make_record("info");
        console->append(record);
        require(counting->calls_.load() == 0, "console threshold filters INFO below WARN before formatting");
        record.severity = level::warn;
        console->append(record);
        require(counting->calls_.load() == 1, "console appender formats at the threshold");
        console->flush();
    }

    rain_fn test_format_error_count() -> void {
        logging_system system;
        system.configure(quiet_options());
        auto capture = make_shared<capture_appender>();
        system.add_appender(capture);
        const auto log = system.get_logger("unit.format_error");
        const auto before = system.statistics();
        log.info("{", 1);
        const auto after = system.statistics();
        require(after.format_errors == before.format_errors + 1, "invalid runtime format increments format_errors");
        require(after.accepted == before.accepted, "failed formatting does not accept an event");
        require(capture->count() == 0, "failed formatting does not invoke appenders");
    }

    // ---- file output and rotation -------------------------------------------------

    rain_fn append_messages(shared_ptr<appender> target, const rainy::core::collections::vector<const char *> &messages) -> void {
        for (const char *text: messages) {
            target->append(make_record(text));
        }
        target->flush();
    }

    rain_fn test_restart_append() -> void {
        const string directory = make_temp_directory("restart");
        const string path = join_path(directory, "app.log");
        {
            auto appender = make_file_appender(view(path), make_pattern_formatter("%m%n"));
            appender->append(make_record("first"));
            appender->flush();
        }
        {
            auto appender = make_file_appender(view(path), make_pattern_formatter("%m%n"));
            appender->append(make_record("second"));
            appender->flush();
        }
        const string content = read_text_file(path);
        require(equal(view(content), "first\nsecond\n"), "restarting a file appender continues appending");
        cleanup_directory(directory);
    }

    rain_fn test_rotation_and_history_limit() -> void {
        const string directory = make_temp_directory("rotate");
        const string path = join_path(directory, "app.log");
        {
            auto appender = make_file_appender(view(path), make_pattern_formatter("%m%n"), level::trace, 20, 2);
            rainy::core::collections::vector<const char *> messages;
            messages.push_back("record1");
            messages.push_back("record2");
            messages.push_back("record3");
            messages.push_back("record4");
            messages.push_back("record5");
            messages.push_back("record6");
            messages.push_back("record7");
            messages.push_back("record8");
            append_messages(appender, messages);
        }
        require(equal(view(read_text_file(path)), "record7\nrecord8\n"), "current log holds newest records");
        require(equal(view(read_text_file(path + ".1")), "record5\nrecord6\n"), "history .1 is the first rotation");
        require(equal(view(read_text_file(path + ".2")), "record3\nrecord4\n"), "history .2 is the older rotation");
        require(!file_exists(path + ".3"), "history is limited to max_files");
        require(!contains(view(read_text_file(path + ".2")), "record1"), "oldest rotated data was dropped");
        cleanup_directory(directory);
    }

    rain_fn test_zero_history() -> void {
        const string directory = make_temp_directory("zero_history");
        const string path = join_path(directory, "app.log");
        {
            auto appender = make_file_appender(view(path), make_pattern_formatter("%m%n"), level::trace, 8, 0);
            rainy::core::collections::vector<const char *> messages;
            messages.push_back("first");
            messages.push_back("second");
            messages.push_back("third");
            append_messages(appender, messages);
        }
        require(!file_exists(path + ".1"), "max_files=0 keeps no history file");
        require(equal(view(read_text_file(path)), "third\n"), "max_files=0 recreates the current file on rotation");
        cleanup_directory(directory);
    }

    rain_fn test_rotation_disabled() -> void {
        const string directory = make_temp_directory("no_rotate");
        const string path = join_path(directory, "app.log");
        string big(200, 'x');
        {
            auto appender = make_file_appender(view(path), make_pattern_formatter("%m%n"), level::trace, 0, 2);
            rainy::core::collections::vector<const char *> messages;
            const string first = big + "1";
            const string second = big + "2";
            const string third = big + "3";
            messages.push_back(view(first).data());
            messages.push_back(view(second).data());
            messages.push_back(view(third).data());
            append_messages(appender, messages);
        }
        require(!file_exists(path + ".1"), "max_file_size=0 never rotates");
        const string content = read_text_file(path);
        require(contains(view(content), view(big + "1")) && contains(view(content), view(big + "3")),
                "all oversized records remain in the current file when rotation is disabled");
        cleanup_directory(directory);
    }

    rain_fn test_oversized_single_record() -> void {
        const string directory = make_temp_directory("oversized");
        const string path = join_path(directory, "app.log");
        const string huge(50, 'H');
        {
            auto appender = make_file_appender(view(path), make_pattern_formatter("%m%n"), level::trace, 8, 3);
            appender->append(make_record("small"));
            appender->append(make_record(view(huge).data()));
            appender->append(make_record("tail"));
        }
        require(equal(view(read_text_file(path)), "tail\n"), "small record after oversized item becomes current");
        const string oversized = read_text_file(path + ".1");
        require(equal(view(oversized), view(huge + "\n")), "oversized record is not truncated");
        require(oversized.size() > 8, "oversized record is allowed to exceed the size threshold alone");
        require(equal(view(read_text_file(path + ".2")), "small\n"), "record before oversized item is history");
        require(!file_exists(path + ".3"), "oversized handling does not loop rotation");
        cleanup_directory(directory);
    }

    rain_fn test_file_threshold() -> void {
        const string directory = make_temp_directory("threshold");
        const string path = join_path(directory, "app.log");
        {
            logging_system system;
            logging_options options = quiet_options();
            options.root_level = level::trace;
            options.file_name = path;
            options.file_threshold = level::warn;
            options.file_pattern = "%p %m%n";
            system.configure(options);
            system.start();
            const auto log = system.get_logger("unit.file_threshold");
            log.info("hidden");
            log.warn("shown warn");
            log.error("shown error");
            system.flush();
            system.shutdown();
        }
        const string content = read_text_file(path);
        require(!contains(view(content), "hidden"), "file threshold filters lower severity records");
        require(contains(view(content), "WARN shown warn"), "file threshold emits WARN");
        require(contains(view(content), "ERROR shown error"), "file threshold emits ERROR");
        cleanup_directory(directory);
    }

    rain_fn test_file_appender_error_isolation() -> void {
        const string directory = make_temp_directory("error");
        const string blocked = join_path(directory, "blocked.log");
        std::error_code error;
        fs::create_directories(fs::path{blocked}, error);
        require(!error, "create directory that collides with the log file name");
        logging_system system;
        logging_options options = quiet_options();
        options.file_name = blocked;
        options.file_pattern = "%m%n";
        system.configure(options);
        auto capture = make_shared<capture_appender>();
        system.add_appender(capture);
        const auto log = system.get_logger("unit.file_error");
        log.info("still delivered");
        system.flush();
        const auto statistics = system.statistics();
        require(statistics.appender_errors >= 1, "failing file sink increments appender_errors");
        require(capture->count() == 1, "failing file sink does not stop other appenders");
        system.shutdown();
        cleanup_directory(directory);
    }

    class chunk_writer final : public implements::file_write_target {
    public:
        chunk_writer(std::size_t chunk, std::size_t fail_call) : chunk_(chunk), fail_call_(fail_call) {
        }

        rain_fn write_some(std::uint64_t offset, const void *data, std::size_t size, bool &failed) -> std::size_t override {
            ++calls_;
            require(offset == data_.size(), "sequential offset passed to writer");
            if (fail_call_ != 0 && calls_ == fail_call_) {
                failed = true;
                return 0;
            }
            const std::size_t count = size < chunk_ ? size : chunk_;
            data_.append(static_cast<const char *>(data), count);
            failed = false;
            return count;
        }

        std::size_t chunk_;
        std::size_t fail_call_;
        std::size_t calls_{0};
        string data_;
    };

    rain_fn test_short_write_and_error_loop() -> void {
        const char *payload = "abcdefghij";
        {
            chunk_writer writer(2, 0);
            const std::size_t written = implements::write_all_bytes(writer, 0, payload, 10);
            require(written == 10, "write_all_bytes loops over short writes");
            require(equal(view(writer.data_), "abcdefghij"), "short writes reassemble the full payload");
            require(writer.calls_ == 5, "writer is called once per short write");
        }
        {
            chunk_writer writer(2, 3);
            const std::size_t written = implements::write_all_bytes(writer, 0, payload, 10);
            require(written == 4, "write_all_bytes reports bytes written before an error");
            require(equal(view(writer.data_), "abcd"), "partial bytes are preserved on error");
            require(writer.calls_ == 3, "writer stops after an error call");
        }
        {
            chunk_writer writer(0, 0);
            const std::size_t written = implements::write_all_bytes(writer, 0, payload, 10);
            require(written == 0, "zero progress is treated as failure, not an infinite loop");
        }
    }

    rain_fn test_exception_appender_isolation() -> void {
        class throwing_appender final : public appender {
        public:
            rain_fn append(const log_record &) -> void override {
                throw implements::formatter_failure{};
            }
            rain_fn flush() -> void override {
                throw 42;
            }
        };
        logging_system system;
        system.configure(quiet_options());
        auto throwing = make_shared<throwing_appender>();
        auto capture = make_shared<capture_appender>();
        system.add_appender(throwing);
        system.add_appender(capture);
        const auto log = system.get_logger("unit.isolation");
        log.info("before");
        log.info("after");
        system.flush();
        require(capture->count() == 2, "a failing appender does not block later appenders");
        const auto statistics = system.statistics();
        require(statistics.format_errors == 2, "formatter failure marker counted as format error");
        require(statistics.appender_errors == 1, "throwing flush counted as appender error");
    }
}

rain_fn main() -> int {
    test_levels();
    test_pattern_formatter();
    test_json_formatter();
    test_invalid_patterns();
    test_logger_and_custom_appender();
    test_invalid_category_lookup_keeps_configuration();
    test_disabled_fast_path_and_dynamic_level();
    test_console_threshold();
    test_format_error_count();
    test_restart_append();
    test_rotation_and_history_limit();
    test_zero_history();
    test_rotation_disabled();
    test_oversized_single_record();
    test_file_threshold();
    test_file_appender_error_isolation();
    test_short_write_and_error_loop();
    test_exception_appender_isolation();
    std::printf("logging tests passed\n");
    return 0;
}
