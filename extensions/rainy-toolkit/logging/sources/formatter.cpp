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
#include <rainy/logging/formatter.hpp>
#include <rainy/logging/implements.hpp>

#include <rainy/core/memory/shared_ptr.hpp>

namespace rainy::logging::implements {
    namespace {
        rain_fn as_view(const string &value) noexcept -> string_view {
            return string_view{value.data(), value.size()};
        }

        rain_fn append_unsigned(string &out, unsigned long long value) -> void {
            char buffer[32];
            std::size_t count = 0;
            do {
                buffer[count++] = static_cast<char>('0' + static_cast<unsigned>(value % 10ULL));
                value /= 10ULL;
            } while (value != 0);
            while (count != 0) {
                out.push_back(buffer[--count]);
            }
        }

        rain_fn append_signed(string &out, long long value) -> void {
            if (value < 0) {
                out.push_back('-');
                const auto magnitude = static_cast<unsigned long long>(-(value + 1)) + 1ULL;
                append_unsigned(out, magnitude);
            } else {
                append_unsigned(out, static_cast<unsigned long long>(value));
            }
        }

        rain_fn append_padded_unsigned(string &out, unsigned value, unsigned width) -> void {
            char buffer[16];
            std::size_t count = 0;
            do {
                buffer[count++] = static_cast<char>('0' + value % 10U);
                value /= 10U;
            } while (value != 0 && count < sizeof(buffer));
            while (count < width && count < sizeof(buffer)) {
                buffer[count++] = '0';
            }
            while (count != 0) {
                out.push_back(buffer[--count]);
            }
        }

        rain_fn append_hex2(string &out, unsigned value) -> void {
            static constexpr char digits[] = "0123456789abcdef";
            out.push_back(digits[(value >> 4) & 0x0F]);
            out.push_back(digits[value & 0x0F]);
        }

        // UTC ISO-8601 with millisecond precision, e.g. 2026-12-29T08:52:36.123Z.
        // Integer calendar arithmetic avoids locale- and timezone-dependent CRT.
        rain_fn append_utc_iso(string &out, long long unix_time_ms) -> void {
            long long days = unix_time_ms / 86400000LL;
            long long remainder = unix_time_ms % 86400000LL;
            if (remainder < 0) {
                remainder += 86400000LL;
                --days;
            }
            const long long z = days + 719468LL;
            const long long era = (z >= 0 ? z : z - 146096LL) / 146097LL;
            const unsigned doe = static_cast<unsigned>(z - era * 146097LL);
            const unsigned yoe = (doe - doe / 1460U + doe / 36524U - doe / 146096U) / 365U;
            long long year = static_cast<long long>(yoe) + era * 400LL;
            const unsigned doy = doe - (365U * yoe + yoe / 4U - yoe / 100U);
            const unsigned mp = (5U * doy + 2U) / 153U;
            const unsigned day = doy - (153U * mp + 2U) / 5U + 1U;
            const int month = static_cast<int>(mp) + (mp < 10U ? 3 : -9);
            year += (month <= 2) ? 1 : 0;

            if (year < 0) {
                out.push_back('-');
                year = -year;
            }
            append_padded_unsigned(out, static_cast<unsigned>(year), 4);
            out.push_back('-');
            append_padded_unsigned(out, static_cast<unsigned>(month), 2);
            out.push_back('-');
            append_padded_unsigned(out, day, 2);
            out.push_back('T');
            append_padded_unsigned(out, static_cast<unsigned>(remainder / 3600000LL), 2);
            out.push_back(':');
            append_padded_unsigned(out, static_cast<unsigned>((remainder / 60000LL) % 60LL), 2);
            out.push_back(':');
            append_padded_unsigned(out, static_cast<unsigned>((remainder / 1000LL) % 60LL), 2);
            out.push_back('.');
            append_padded_unsigned(out, static_cast<unsigned>(remainder % 1000LL), 3);
            out.push_back('Z');
        }

        // Keeps the default single-line pattern safe when a user message
        // contains line breaks or other C0/DEL control characters.
        rain_fn append_escaped_controls(string &out, string_view text) -> void {
            for (const char ch: text) {
                const unsigned char byte = static_cast<unsigned char>(ch);
                switch (byte) {
                    case '\n':
                        out += "\\n";
                        break;
                    case '\r':
                        out += "\\r";
                        break;
                    case '\t':
                        out += "\\t";
                        break;
                    case '\b':
                        out += "\\b";
                        break;
                    case '\f':
                        out += "\\f";
                        break;
                    default:
                        if (byte < 0x20 || byte == 0x7F) {
                            out += "\\x";
                            append_hex2(out, byte);
                        } else {
                            out.push_back(ch);
                        }
                        break;
                }
            }
        }

        // Produces a valid JSON string body. Invalid UTF-8 bytes are replaced
        // with U+FFFD so the resulting JSON Lines stream stays valid UTF-8.
        rain_fn append_json_escaped(string &out, string_view text) -> void {
            const auto *data = reinterpret_cast<const unsigned char *>(text.data());
            const std::size_t size = text.size();
            std::size_t i = 0;
            while (i < size) {
                const unsigned char byte = data[i];
                if (byte == '"') {
                    out += "\\\"";
                    ++i;
                } else if (byte == '\\') {
                    out += "\\\\";
                    ++i;
                } else if (byte == '\b') {
                    out += "\\b";
                    ++i;
                } else if (byte == '\f') {
                    out += "\\f";
                    ++i;
                } else if (byte == '\n') {
                    out += "\\n";
                    ++i;
                } else if (byte == '\r') {
                    out += "\\r";
                    ++i;
                } else if (byte == '\t') {
                    out += "\\t";
                    ++i;
                } else if (byte < 0x20 || byte == 0x7F) {
                    out += "\\u00";
                    append_hex2(out, byte);
                    ++i;
                } else if (byte < 0x80) {
                    out.push_back(static_cast<char>(byte));
                    ++i;
                } else {
                    std::size_t length = 0;
                    unsigned code_point = 0;
                    unsigned minimum = 0;
                    if (byte >= 0xC2 && byte <= 0xDF) {
                        length = 2;
                        code_point = byte & 0x1F;
                        minimum = 0x80;
                    } else if (byte >= 0xE0 && byte <= 0xEF) {
                        length = 3;
                        code_point = byte & 0x0F;
                        minimum = 0x800;
                    } else if (byte >= 0xF0 && byte <= 0xF4) {
                        length = 4;
                        code_point = byte & 0x07;
                        minimum = 0x10000;
                    }
                    bool valid = length != 0 && i + length <= size;
                    if (valid) {
                        for (std::size_t k = 1; k < length; ++k) {
                            const unsigned char continuation = data[i + k];
                            if ((continuation & 0xC0) != 0x80) {
                                valid = false;
                                break;
                            }
                            code_point = (code_point << 6) | (continuation & 0x3F);
                        }
                        if (valid &&
                            (code_point < minimum || code_point > 0x10FFFF || (code_point >= 0xD800 && code_point <= 0xDFFF))) {
                            valid = false;
                        }
                    }
                    if (valid) {
                        for (std::size_t k = 0; k < length; ++k) {
                            out.push_back(static_cast<char>(data[i + k]));
                        }
                        i += length;
                    } else {
                        out += "\\ufffd";
                        ++i;
                    }
                }
            }
        }

        enum class token_kind : unsigned char {
            literal,
            timestamp,
            thread_id,
            severity,
            category,
            message,
            newline,
            file,
            line,
            function
        };

        struct pattern_token {
            token_kind kind{token_kind::literal};
            unsigned int width{};
            bool left{false};
            string literal;
        };

        class pattern_formatter final : public formatter {
        public:
            explicit pattern_formatter(string_view pattern) {
                compile(pattern);
            }

            rain_fn format(const log_record &record) const -> string override {
                string result;
                result.reserve(record.message.size() + 72);
                for (const auto &token: tokens_) {
                    if (token.width == 0) {
                        append_token(result, token, record);
                        continue;
                    }
                    string value;
                    append_token(value, token, record);
                    const std::size_t value_size = value.size();
                    const std::size_t width = token.width;
                    if (!token.left && value_size < width) {
                        result.append(static_cast<std::size_t>(width) - value_size, ' ');
                    }
                    result += value;
                    if (token.left && value_size < width) {
                        result.append(static_cast<std::size_t>(width) - value_size, ' ');
                    }
                }
                return result;
            }

        private:
            static rain_fn append_token(string &out, const pattern_token &token, const log_record &record) -> void {
                switch (token.kind) {
                    case token_kind::literal:
                        out += token.literal;
                        break;
                    case token_kind::timestamp:
                        append_utc_iso(out, record.unix_time_ms);
                        break;
                    case token_kind::thread_id:
                        append_unsigned(out, record.thread_id);
                        break;
                    case token_kind::severity:
                        out += level_name(record.severity);
                        break;
                    case token_kind::category:
                        append_escaped_controls(out, as_view(record.category));
                        break;
                    case token_kind::message:
                        append_escaped_controls(out, as_view(record.message));
                        break;
                    case token_kind::newline:
                        out.push_back('\n');
                        break;
                    case token_kind::file:
                        append_escaped_controls(out, as_view(record.file));
                        break;
                    case token_kind::line:
                        append_unsigned(out, record.line);
                        break;
                    case token_kind::function:
                        append_escaped_controls(out, as_view(record.function));
                        break;
                }
            }

            rain_fn compile(string_view pattern) -> void {
                std::size_t i = 0;
                while (i < pattern.size()) {
                    if (pattern[i] != '%') {
                        const std::size_t start = i;
                        while (i < pattern.size() && pattern[i] != '%') {
                            ++i;
                        }
                        pattern_token token;
                        token.kind = token_kind::literal;
                        token.literal = string(pattern.substr(start, i - start));
                        tokens_.push_back(rainy::utility::move(token));
                        continue;
                    }
                    const std::size_t directive = i;
                    ++i;
                    if (i >= pattern.size()) {
                        fail_incomplete(directive);
                    }
                    bool left = false;
                    if (pattern[i] == '-') {
                        left = true;
                        ++i;
                    }
                    unsigned int width = 0;
                    bool has_width = false;
                    while (i < pattern.size() && pattern[i] >= '0' && pattern[i] <= '9') {
                        has_width = true;
                        width = width * 10U + static_cast<unsigned>(pattern[i] - '0');
                        if (width > 1000000U) {
                            const auto message =
                                rainy::core::text::format("Logging pattern directive at offset {} has an excessive width.", directive);
                            throw_logic_error(message.c_str());
                        }
                        ++i;
                    }
                    if (i >= pattern.size()) {
                        fail_incomplete(directive);
                    }
                    const char specifier = pattern[i++];
                    pattern_token token;
                    token.width = width;
                    token.left = left;
                    switch (specifier) {
                        case 'd':
                            token.kind = token_kind::timestamp;
                            break;
                        case 't':
                            token.kind = token_kind::thread_id;
                            break;
                        case 'p':
                            token.kind = token_kind::severity;
                            break;
                        case 'c':
                            token.kind = token_kind::category;
                            break;
                        case 'm':
                            token.kind = token_kind::message;
                            break;
                        case 'n':
                            token.kind = token_kind::newline;
                            break;
                        case 'f':
                            token.kind = token_kind::file;
                            break;
                        case 'l':
                            token.kind = token_kind::line;
                            break;
                        case 'M':
                            token.kind = token_kind::function;
                            break;
                        case '%':
                            token.kind = token_kind::literal;
                            token.literal = "%";
                            break;
                        default: {
                            const auto message = rainy::core::text::format("Unsupported logging pattern directive '%{}' at offset {}.",
                                                                           specifier, directive);
                            throw_logic_error(message.c_str());
                        }
                    }
                    if ((specifier == '%' || specifier == 'n') && (has_width || left)) {
                        const auto message = rainy::core::text::format(
                            "Unsupported width or alignment on logging pattern directive '%{}' at offset {}.", specifier, directive);
                        throw_logic_error(message.c_str());
                    }
                    tokens_.push_back(rainy::utility::move(token));
                }
            }

            RAINY_NORETURN static rain_fn fail_incomplete(std::size_t offset) -> void {
                const auto message = rainy::core::text::format("Incomplete logging pattern directive at offset {}.", offset);
                throw_logic_error(message.c_str());
            }

            rainy::core::collections::vector<pattern_token> tokens_;
        };

        class json_formatter final : public formatter {
        public:
            rain_fn format(const log_record &record) const -> string override {
                string result;
                result.reserve(record.message.size() + record.category.size() + record.file.size() + record.function.size() + 192);
                result += "{\"timestamp\":\"";
                append_utc_iso(result, record.unix_time_ms);
                result += "\",\"unix_time_ms\":";
                append_signed(result, record.unix_time_ms);
                result += ",\"thread_id\":";
                append_unsigned(result, record.thread_id);
                result += ",\"level\":\"";
                append_json_escaped(result, level_name(record.severity));
                result += "\",\"category\":\"";
                append_json_escaped(result, as_view(record.category));
                result += "\",\"message\":\"";
                append_json_escaped(result, as_view(record.message));
                result += "\",\"file\":\"";
                append_json_escaped(result, as_view(record.file));
                result += "\",\"line\":";
                append_unsigned(result, record.line);
                result += ",\"function\":\"";
                append_json_escaped(result, as_view(record.function));
                result += "\"}\n";
                return result;
            }
        };
    }
}

namespace rainy::logging {
    rain_fn make_pattern_formatter(string_view pattern) -> shared_ptr<formatter> {
        return rainy::core::memory::make_shared<implements::pattern_formatter>(pattern);
    }

    rain_fn make_json_formatter() -> shared_ptr<formatter> {
        return rainy::core::memory::make_shared<implements::json_formatter>();
    }
}
