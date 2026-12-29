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
#ifndef RAINY_LOGGING_IMPLEMENTS_HPP
#define RAINY_LOGGING_IMPLEMENTS_HPP

#include <rainy/core/collections/vector.hpp>
#include <rainy/core/concurrency/atomic.hpp>
#include <rainy/core/diagnostics/exceptions.hpp>
#include <rainy/core/memory/shared_ptr.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/format.hpp>
#include <rainy/foundation/concurrency/condition_variable.hpp>
#include <rainy/foundation/concurrency/mutex.hpp>
#include <rainy/foundation/concurrency/thread.hpp>
#include <rainy/logging/appender.hpp>
#include <rainy/logging/record.hpp>

// Internal state shared by the logging implementation translation units.
namespace rainy::logging::implements {
    // Marker thrown by built-in appenders when their formatter fails. It lets
    // the dispatcher distinguish format failures from output failures without
    // letting the exception escape the logging system.
    struct formatter_failure {};

    RAINY_NORETURN inline rain_fn throw_logic_error(const char *message) -> void {
        rainy::core::exceptions::throw_exception(rainy::core::exceptions::logic::logic_error{message});
    }

    RAINY_NORETURN inline rain_fn throw_runtime_error(const char *message) -> void {
        rainy::core::exceptions::throw_exception(rainy::core::exceptions::runtime::runtime_error{message});
    }

    class logging_state;

    // Cached per-category state shared by every logger with the same name.
    // It keeps the owning logging_state alive so old loggers stay safe.
    class logger_state {
    public:
        logger_state(shared_ptr<logging_state> owner, string category_name, level initial) :
            name(rainy::utility::move(category_name)), owner(rainy::utility::move(owner)),
            threshold(static_cast<unsigned char>(initial)) {
        }

        string name;
        shared_ptr<logging_state> owner;
        rainy::core::concurrency::atomic<unsigned char> threshold;
    };

    struct log_queue_item {
        log_record record;
        unsigned long long flush_token{};
    };

    class logging_state {
    public:
        logging_state();
        ~logging_state();
        logging_state(const logging_state &) = delete;
        logging_state &operator=(const logging_state &) = delete;

        rain_fn configure(const logging_options &options) -> void;
        rain_fn add_appender(shared_ptr<appender> target) -> void;
        rain_fn set_level(string_view category, level threshold) -> void;
        RAINY_NODISCARD rain_fn effective_level(string_view category) const -> level;
        RAINY_NODISCARD rain_fn acquire_logger_state(string_view category, const shared_ptr<logging_state> &self)
            -> shared_ptr<logger_state>;
        RAINY_NODISCARD rain_fn statistics() const noexcept -> log_statistics;
        rain_fn start() -> void;
        rain_fn flush() -> void;
        rain_fn shutdown() noexcept -> void;

        // Hot path helpers used by logger and the dispatcher.
        RAINY_NODISCARD rain_fn accepting() const noexcept -> bool {
            return accepting_.load(rainy::core::concurrency::memory_order_acquire);
        }
        rain_fn note_dropped() noexcept -> void {
            dropped_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
        }
        rain_fn submit(log_record &&record) noexcept -> void;
        rain_fn report_format_error() noexcept -> void;

    private:
        struct appender_set {
            rainy::core::collections::vector<shared_ptr<appender>> items;
        };
        struct category_level {
            string name;
            level value{level::info};
        };

        static rain_fn valid_level(level value) noexcept -> bool;
        RAINY_NODISCARD rain_fn effective_level_locked(string_view category) const -> level;
        RAINY_NODISCARD static rain_fn resolve_level(string_view category, level root,
                                                     const rainy::core::collections::vector<category_level> &explicit_levels,
                                                     const category_level_lookup &category_lookup) -> level;
        rain_fn refresh_logger_levels_locked() -> void;
        rain_fn rebuild_appenders_locked() -> void;
        rain_fn apply_configuration(const logging_options &options) -> void;

        rain_fn submit_sync(log_record &&record) noexcept -> void;
        rain_fn enqueue_async(log_record &&record) noexcept -> void;
        rain_fn dispatch_record(const log_record &record) noexcept -> void;
        rain_fn flush_appenders() noexcept -> void;
        rain_fn consumer_loop() noexcept -> void;
        rain_fn report_diagnostic(const char *message) noexcept -> void;

        // Configuration and cached logger state; guarded by config_mutex_.
        mutable rainy::foundation::concurrency::mutex config_mutex_;
        logging_options options_;
        level root_level_{level::info};
        rainy::core::collections::vector<category_level> explicit_levels_;
        rainy::core::collections::vector<shared_ptr<appender>> builtin_appenders_;
        rainy::core::collections::vector<shared_ptr<appender>> custom_appenders_;
        rainy::core::collections::vector<shared_ptr<appender_set>> appender_versions_;
        rainy::core::concurrency::atomic<const appender_set *> current_appenders_{nullptr};
        // Strong cache: categories live until shutdown (which clears this
        // list to break the logger_state -> logging_state ownership cycle).
        rainy::core::collections::vector<shared_ptr<logger_state>> logger_cache_;

        // Lifecycle guarded by lifecycle_mutex_.
        rainy::foundation::concurrency::mutex lifecycle_mutex_;
        bool started_{false};
        bool shutdown_started_{false};

        rainy::core::concurrency::atomic<bool> accepting_{true};
        rainy::core::concurrency::atomic<bool> async_active_{false};

        // Serializes synchronous dispatch and appender flushes.
        rainy::foundation::concurrency::mutex dispatch_mutex_;

        // Bounded asynchronous queue; guarded by queue_mutex_.
        rainy::foundation::concurrency::mutex queue_mutex_;
        rainy::foundation::concurrency::condition_variable not_empty_;
        rainy::foundation::concurrency::condition_variable not_full_;
        rainy::foundation::concurrency::condition_variable flush_completed_;
        rainy::core::collections::vector<log_queue_item> queue_;
        std::size_t queue_head_{0};
        std::size_t queue_tail_{0};
        std::size_t queue_count_{0};
        std::size_t queue_capacity_{0};
        bool async_closed_{false};
        bool worker_exited_{false};
        unsigned long long last_flush_token_{0};
        unsigned long long completed_flush_token_{0};
        rainy::foundation::concurrency::thread consumer_;
        rainy::core::concurrency::atomic<unsigned long long> consumer_thread_id_{0};

        // Counters.
        rainy::core::concurrency::atomic<unsigned long long> accepted_{0};
        rainy::core::concurrency::atomic<unsigned long long> dropped_{0};
        rainy::core::concurrency::atomic<unsigned long long> format_errors_{0};
        rainy::core::concurrency::atomic<unsigned long long> appender_errors_{0};
        rainy::core::concurrency::atomic<unsigned long long> last_diagnostic_ms_{0};
    };

    RAINY_NODISCARD rain_fn unix_time_ms_now() noexcept -> long long;
}

#endif
