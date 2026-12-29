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
#include <rainy/logging/implements.hpp>
#include <rainy/logging/logging_system.hpp>

#include <chrono>
#include <cstdio>
#include <rainy/core/layer.hpp>

namespace rainy::logging::implements {
    namespace {
        rain_fn as_view(const string &value) noexcept -> string_view {
            return string_view{value.data(), value.size()};
        }

        // Thread-local stack of systems currently dispatching on this thread.
        // A reentrant call into the same system is rejected before it can
        // wait on any lock held by the outer dispatch.
        struct dispatch_node {
            const implements::logging_state *state;
            dispatch_node *previous;
        };

        thread_local dispatch_node *current_dispatch = nullptr;

        rain_fn is_dispatching(const implements::logging_state *state) noexcept -> bool {
            for (const dispatch_node *node = current_dispatch; node != nullptr; node = node->previous) {
                if (node->state == state) {
                    return true;
                }
            }
            return false;
        }

        class dispatch_scope {
        public:
            explicit dispatch_scope(const implements::logging_state *state) noexcept : node_{state, current_dispatch} {
                current_dispatch = &node_;
            }

            ~dispatch_scope() noexcept {
                current_dispatch = node_.previous;
            }

            dispatch_scope(const dispatch_scope &) = delete;
            dispatch_scope &operator=(const dispatch_scope &) = delete;

        private:
            dispatch_node node_;
        };
    }

    rain_fn logging_state::valid_level(level value) noexcept -> bool {
        return static_cast<unsigned char>(value) <= static_cast<unsigned char>(level::off);
    }

    logging_state::logging_state() {
        configure(logging_options{});
    }

    logging_state::~logging_state() {
        shutdown();
    }

    rain_fn logging_state::resolve_level(string_view category, level root,
                                         const rainy::core::collections::vector<category_level> &explicit_levels,
                                         const category_level_lookup &category_lookup) -> level {
        if (!category.empty() && !(category.size() == 4 && category == "root")) {
            string_view current = category;
            for (;;) {
                for (const auto &entry: explicit_levels) {
                    if (as_view(entry.name) == current) {
                        return entry.value;
                    }
                }
                if (category_lookup) {
                    const auto configured = category_lookup(current);
                    if (configured.has_value()) {
                        if (!valid_level(*configured)) {
                            throw_logic_error("The category lookup returned an invalid logging level.");
                        }
                        return *configured;
                    }
                }
                const std::size_t dot = current.rfind('.');
                if (dot == string_view::npos) {
                    break;
                }
                current = current.substr(0, dot);
                if (current.empty()) {
                    break;
                }
            }
        }
        for (const auto &entry: explicit_levels) {
            if (as_view(entry.name) == "root") {
                return entry.value;
            }
        }
        return root;
    }

    rain_fn logging_state::effective_level_locked(string_view category) const -> level {
        return resolve_level(category, root_level_, explicit_levels_, options_.category_lookup);
    }

    rain_fn logging_state::refresh_logger_levels_locked() -> void {
        rainy::core::collections::vector<unsigned char> levels;
        levels.reserve(logger_cache_.size());
        for (const auto &state: logger_cache_) {
            const level resolved = effective_level_locked(as_view(state->name));
            levels.push_back(static_cast<unsigned char>(resolved));
        }
        for (std::size_t i = 0; i < logger_cache_.size(); ++i) {
            logger_cache_[i]->threshold.store(levels[i], rainy::core::concurrency::memory_order_release);
        }
    }

    rain_fn logging_state::rebuild_appenders_locked() -> void {
        auto set = rainy::core::memory::make_shared<appender_set>();
        set->items.reserve(builtin_appenders_.size() + custom_appenders_.size());
        for (const auto &appender: builtin_appenders_) {
            set->items.push_back(appender);
        }
        for (const auto &appender: custom_appenders_) {
            set->items.push_back(appender);
        }
        appender_versions_.push_back(set);
        current_appenders_.store(set.get(), rainy::core::concurrency::memory_order_release);
    }

    rain_fn logging_state::apply_configuration(const logging_options &options) -> void {
        rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> lifecycle_guard(lifecycle_mutex_);
        if (started_) {
            throw_logic_error("The logging system cannot be configured after start.");
        }
        if (shutdown_started_) {
            throw_logic_error("The logging system cannot be configured after shutdown.");
        }
        if (!valid_level(options.root_level)) {
            throw_logic_error("The logging root level is invalid.");
        }
        if (!valid_level(options.console_threshold)) {
            throw_logic_error("The logging console threshold is invalid.");
        }
        if (!valid_level(options.file_threshold)) {
            throw_logic_error("The logging file threshold is invalid.");
        }
        if (static_cast<unsigned char>(options.overflow) > static_cast<unsigned char>(overflow_policy::drop_newest)) {
            throw_logic_error("logging.async.overflow must be 'block' or 'drop_newest'.");
        }
        if (options.asynchronous && options.queue_capacity == 0) {
            throw_logic_error("logging.async.queue-capacity must be greater than zero when asynchronous logging is enabled.");
        }

        rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> config_guard(config_mutex_);

        rainy::core::collections::vector<shared_ptr<appender>> new_builtin;
        if (options.console_enabled) {
            shared_ptr<formatter> console_format =
                options.console_json ? make_json_formatter() : make_pattern_formatter(options.console_pattern);
            new_builtin.push_back(make_console_appender(rainy::utility::move(console_format), options.console_threshold));
        }
        if (!options.file_name.empty()) {
            shared_ptr<formatter> file_format =
                options.file_json ? make_json_formatter() : make_pattern_formatter(options.file_pattern);
            new_builtin.push_back(make_file_appender(options.file_name, rainy::utility::move(file_format), options.file_threshold,
                                                     options.max_file_size, options.max_files));
        }

        rainy::core::collections::vector<log_queue_item> new_queue;
        if (options.asynchronous) {
            new_queue.resize(options.queue_capacity);
        }

        // Preflight the levels of already-cached loggers against the new
        // configuration so an invalid category value throws before commit.
        rainy::core::collections::vector<rainy::core::memory::shared_ptr<logger_state>> live;
        rainy::core::collections::vector<unsigned char> new_levels;
        for (const auto &state: logger_cache_) {
            const level resolved = resolve_level(as_view(state->name), options.root_level, explicit_levels_, options.category_lookup);
            live.push_back(state);
            new_levels.push_back(static_cast<unsigned char>(resolved));
        }

        auto new_set = rainy::core::memory::make_shared<appender_set>();
        new_set->items.reserve(new_builtin.size() + custom_appenders_.size());
        for (const auto &appender: new_builtin) {
            new_set->items.push_back(appender);
        }
        for (const auto &appender: custom_appenders_) {
            new_set->items.push_back(appender);
        }

        // Commit; all fallible validation/building above this point has
        // completed, leaving the old configuration intact on failure.
        options_ = options;
        root_level_ = options.root_level;
        builtin_appenders_ = rainy::utility::move(new_builtin);
        if (options.asynchronous) {
            queue_ = rainy::utility::move(new_queue);
            queue_head_ = 0;
            queue_tail_ = 0;
            queue_count_ = 0;
            queue_capacity_ = options.queue_capacity;
        } else {
            queue_.clear();
            queue_head_ = 0;
            queue_tail_ = 0;
            queue_count_ = 0;
            queue_capacity_ = 0;
        }
        appender_versions_.push_back(new_set);
        current_appenders_.store(new_set.get(), rainy::core::concurrency::memory_order_release);
        for (std::size_t i = 0; i < live.size(); ++i) {
            live[i]->threshold.store(new_levels[i], rainy::core::concurrency::memory_order_release);
        }
    }

    rain_fn logging_state::configure(const logging_options &options) -> void {
        apply_configuration(options);
    }

    rain_fn logging_state::add_appender(shared_ptr<appender> target) -> void {
        if (!target) {
            throw_logic_error("Cannot add a null logging appender.");
        }
        rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> lifecycle_guard(lifecycle_mutex_);
        if (started_) {
            throw_logic_error("Logging appenders can only be added before start.");
        }
        if (shutdown_started_) {
            throw_logic_error("Logging appenders can only be added before shutdown.");
        }
        rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> config_guard(config_mutex_);
        custom_appenders_.push_back(rainy::utility::move(target));
        rebuild_appenders_locked();
    }

    rain_fn logging_state::set_level(string_view category, level threshold) -> void {
        if (!valid_level(threshold)) {
            throw_logic_error("set_level received an invalid logging level.");
        }
        rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> config_guard(config_mutex_);
        const string_view name = category.empty() ? string_view{"root"} : category;
        bool replaced = false;
        for (auto &entry: explicit_levels_) {
            if (as_view(entry.name) == name) {
                entry.value = threshold;
                replaced = true;
                break;
            }
        }
        if (!replaced) {
            explicit_levels_.push_back(category_level{string(name), threshold});
        }
        refresh_logger_levels_locked();
    }

    rain_fn logging_state::effective_level(string_view category) const -> level {
        rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> config_guard(config_mutex_);
        return effective_level_locked(category);
    }

    rain_fn logging_state::acquire_logger_state(string_view category, const shared_ptr<logging_state> &self)
        -> shared_ptr<logger_state> {
        rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> config_guard(config_mutex_);
        for (const auto &state: logger_cache_) {
            if (as_view(state->name) == category) {
                return state;
            }
        }
        const level initial = effective_level_locked(category);
        auto state = rainy::core::memory::make_shared<logger_state>(self, string(category), initial);
        // A stopped system must not recreate the strong cache ownership cycle.
        if (accepting_.load(rainy::core::concurrency::memory_order_acquire)) {
            logger_cache_.push_back(state);
        }
        return state;
    }

    rain_fn logging_state::statistics() const noexcept -> log_statistics {
        log_statistics result;
        result.accepted = accepted_.load(rainy::core::concurrency::memory_order_relaxed);
        result.dropped = dropped_.load(rainy::core::concurrency::memory_order_relaxed);
        result.format_errors = format_errors_.load(rainy::core::concurrency::memory_order_relaxed);
        result.appender_errors = appender_errors_.load(rainy::core::concurrency::memory_order_relaxed);
        return result;
    }

    rain_fn logging_state::start() -> void {
        rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> lifecycle_guard(lifecycle_mutex_);
        if (started_ || shutdown_started_) {
            return;
        }
        started_ = true;
        if (!options_.asynchronous) {
            return;
        }
        {
            rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> queue_guard(queue_mutex_);
            async_closed_ = false;
            worker_exited_ = false;
        }
        // Set async_active while holding the dispatch mutex so an
        // in-flight synchronous dispatch finishes before the consumer
        // begins and no two threads ever call appenders concurrently.
        rainy::foundation::concurrency::unique_lock<rainy::foundation::concurrency::mutex> dispatch_guard(dispatch_mutex_);
        try {
            consumer_.start([this] { consumer_loop(); });
            // Publish only after a worker exists. Producers unable to observe
            // async_active wait on dispatch_mutex_ and recheck after startup.
            async_active_.store(true, rainy::core::concurrency::memory_order_release);
        } catch (...) {
            async_active_.store(false, rainy::core::concurrency::memory_order_release);
            started_ = false;
            throw;
        }
    }

    rain_fn logging_state::flush() -> void {
        if (is_dispatching(this)) {
            return;
        }
        if (!async_active_.load(rainy::core::concurrency::memory_order_acquire)) {
            rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> dispatch_guard(dispatch_mutex_);
            // start() may have switched to asynchronous dispatch while we
            // were waiting; never flush concurrently with the consumer.
            if (!async_active_.load(rainy::core::concurrency::memory_order_acquire)) {
                flush_appenders();
                return;
            }
        }
        unsigned long long token = 0;
        {
            rainy::foundation::concurrency::unique_lock<rainy::foundation::concurrency::mutex> lock(queue_mutex_);
            // Capacity waiters use the condition notified on every dequeue;
            // flush_completed_ only signals a processed barrier or shutdown.
            not_full_.wait(lock, [this] {
                return queue_count_ < queue_capacity_ || async_closed_ ||
                       !async_active_.load(rainy::core::concurrency::memory_order_acquire);
            });
            if (async_closed_ || !async_active_.load(rainy::core::concurrency::memory_order_acquire)) {
                flush_completed_.wait(
                    lock, [this] { return worker_exited_ || !async_active_.load(rainy::core::concurrency::memory_order_acquire); });
                return;
            }
            token = ++last_flush_token_;
            auto &slot = queue_[queue_tail_];
            slot.record = log_record{};
            slot.flush_token = token;
            queue_tail_ = (queue_tail_ + 1) % queue_capacity_;
            ++queue_count_;
            not_empty_.notify_one();
        }
        rainy::foundation::concurrency::unique_lock<rainy::foundation::concurrency::mutex> lock(queue_mutex_);
        flush_completed_.wait(lock, [this, token] {
            return completed_flush_token_ >= token || !async_active_.load(rainy::core::concurrency::memory_order_acquire);
        });
    }

    rain_fn logging_state::shutdown() noexcept -> void {
        try {
            const bool reentrant = is_dispatching(this);
            if (reentrant) {
                // Called from inside an appender. Never wait for the
                // dispatch lock or join the consumer thread from here.
                if (!lifecycle_mutex_.try_lock()) {
                    return;
                }
                if (!shutdown_started_) {
                    shutdown_started_ = true;
                    accepting_.store(false, rainy::core::concurrency::memory_order_release);
                    if (async_active_.load(rainy::core::concurrency::memory_order_acquire)) {
                        rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> queue_guard(queue_mutex_);
                        async_closed_ = true;
                        not_empty_.notify_all();
                        not_full_.notify_all();
                        flush_completed_.notify_all();
                    }
                }
                lifecycle_mutex_.unlock();
                {
                    rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> config_guard(config_mutex_);
                    logger_cache_.clear();
                }
                return;
            }
            // Release retired user-owned sinks and callbacks outside all
            // locks. A custom sink may own a logger back into this state.
            decltype(appender_versions_) retired_versions;
            decltype(builtin_appenders_) retired_builtin;
            decltype(custom_appenders_) retired_custom;
            decltype(logger_cache_) retired_loggers;
            category_level_lookup retired_lookup;
            rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> lifecycle_guard(lifecycle_mutex_);
            const bool first = !shutdown_started_;
            if (first) {
                shutdown_started_ = true;
                accepting_.store(false, rainy::core::concurrency::memory_order_release);
            }
            const bool async_active = async_active_.load(rainy::core::concurrency::memory_order_acquire);
            if (async_active) {
                if (first) {
                    rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> queue_guard(queue_mutex_);
                    async_closed_ = true;
                    not_empty_.notify_all();
                    not_full_.notify_all();
                    flush_completed_.notify_all();
                }
                const auto self = rainy::core::layer::get_thread_id();
                if (consumer_thread_id_.load(rainy::core::concurrency::memory_order_acquire) == self) {
                    // Called from inside an appender on the consumer thread.
                    // Let the loop drain and exit; a later external call joins.
                    return;
                }
                if (consumer_.joinable()) {
                    consumer_.join();
                }
            }
            {
                rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> dispatch_guard(dispatch_mutex_);
                if (async_active) {
                    async_active_.store(false, rainy::core::concurrency::memory_order_release);
                } else {
                    flush_appenders();
                }
                // No consumer or synchronous dispatch is using the snapshot.
                rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> config_guard(config_mutex_);
                current_appenders_.store(nullptr, rainy::core::concurrency::memory_order_release);
                retired_versions = rainy::utility::move(appender_versions_);
                retired_builtin = rainy::utility::move(builtin_appenders_);
                retired_custom = rainy::utility::move(custom_appenders_);
                retired_loggers = rainy::utility::move(logger_cache_);
                retired_lookup = rainy::utility::move(options_.category_lookup);
            }
        } catch (...) {
            // shutdown is noexcept; failures from a user appender were
            // already isolated by flush_appenders.
        }
    }

    rain_fn logging_state::submit(log_record &&record) noexcept -> void {
        try {
            if (!accepting_.load(rainy::core::concurrency::memory_order_acquire)) {
                dropped_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
                return;
            }
            if (is_dispatching(this)) {
                dropped_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
                report_diagnostic("Reentrant logging call rejected.");
                return;
            }
            if (async_active_.load(rainy::core::concurrency::memory_order_acquire)) {
                enqueue_async(rainy::utility::move(record));
                return;
            }
            submit_sync(rainy::utility::move(record));
        } catch (...) {
            dropped_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
        }
    }

    rain_fn logging_state::submit_sync(log_record &&record) noexcept -> void {
        try {
            rainy::foundation::concurrency::unique_lock<rainy::foundation::concurrency::mutex> lock(dispatch_mutex_);
            if (!accepting_.load(rainy::core::concurrency::memory_order_acquire)) {
                dropped_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
                return;
            }
            if (async_active_.load(rainy::core::concurrency::memory_order_acquire)) {
                lock.unlock();
                enqueue_async(rainy::utility::move(record));
                return;
            }
            accepted_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
            dispatch_record(record);
        } catch (...) {
            dropped_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
        }
    }

    rain_fn logging_state::enqueue_async(log_record &&record) noexcept -> void {
        try {
            if (is_dispatching(this)) {
                dropped_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
                report_diagnostic("Reentrant logging call rejected.");
                return;
            }
            rainy::foundation::concurrency::unique_lock<rainy::foundation::concurrency::mutex> lock(queue_mutex_);
            for (;;) {
                if (!accepting_.load(rainy::core::concurrency::memory_order_acquire) || async_closed_) {
                    dropped_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
                    return;
                }
                if (queue_count_ < queue_capacity_) {
                    break;
                }
                const bool high_severity = static_cast<unsigned char>(record.severity) >= static_cast<unsigned char>(level::warn);
                if (options_.overflow == overflow_policy::drop_newest && !high_severity) {
                    dropped_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
                    return;
                }
                not_full_.wait(lock);
            }
            auto &slot = queue_[queue_tail_];
            slot.record = rainy::utility::move(record);
            slot.flush_token = 0;
            queue_tail_ = (queue_tail_ + 1) % queue_capacity_;
            ++queue_count_;
            accepted_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
            not_empty_.notify_one();
        } catch (...) {
            dropped_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
        }
    }

    rain_fn logging_state::dispatch_record(const log_record &record) noexcept -> void {
        dispatch_scope scope(this);
        const appender_set *set = current_appenders_.load(rainy::core::concurrency::memory_order_acquire);
        if (set == nullptr) {
            return;
        }
        for (const auto &target: set->items) {
            try {
                target->append(record);
            } catch (const formatter_failure &) {
                format_errors_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
                report_diagnostic("A log formatter failed while producing a record.");
            } catch (...) {
                appender_errors_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
                report_diagnostic("A log appender failed; remaining appenders continue.");
            }
        }
    }

    rain_fn logging_state::flush_appenders() noexcept -> void {
        dispatch_scope scope(this);
        const appender_set *set = current_appenders_.load(rainy::core::concurrency::memory_order_acquire);
        if (set == nullptr) {
            return;
        }
        for (const auto &target: set->items) {
            try {
                target->flush();
            } catch (...) {
                appender_errors_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
                report_diagnostic("A log appender flush failed; remaining appenders continue.");
            }
        }
    }

    rain_fn logging_state::consumer_loop() noexcept -> void {
        consumer_thread_id_.store(rainy::core::layer::get_thread_id(), rainy::core::concurrency::memory_order_release);
        for (;;) {
            log_queue_item item;
            {
                rainy::foundation::concurrency::unique_lock<rainy::foundation::concurrency::mutex> lock(queue_mutex_);
                not_empty_.wait(lock, [this] { return queue_count_ != 0 || async_closed_; });
                if (queue_count_ == 0) {
                    if (async_closed_) {
                        break;
                    }
                    continue;
                }
                item = rainy::utility::move(queue_[queue_head_]);
                queue_head_ = (queue_head_ + 1) % queue_capacity_;
                --queue_count_;
                not_full_.notify_one();
            }
            if (item.flush_token != 0) {
                flush_appenders();
                {
                    rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> lock(queue_mutex_);
                    completed_flush_token_ = item.flush_token;
                    flush_completed_.notify_all();
                }
            } else {
                dispatch_record(item.record);
            }
        }
        flush_appenders();
        {
            rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> lock(queue_mutex_);
            worker_exited_ = true;
            flush_completed_.notify_all();
        }
    }

    rain_fn logging_state::report_diagnostic(const char *message) noexcept -> void {
        try {
            const auto now_ms =
                std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
            const auto now = static_cast<unsigned long long>(now_ms);
            auto last = last_diagnostic_ms_.load(rainy::core::concurrency::memory_order_relaxed);
            if (last != 0 && now >= last && now - last < 1000ULL) {
                return;
            }
            if (!last_diagnostic_ms_.compare_exchange_strong(last, now, rainy::core::concurrency::memory_order_relaxed)) {
                if (last != 0 && now >= last && now - last < 1000ULL) {
                    return;
                }
                last_diagnostic_ms_.store(now, rainy::core::concurrency::memory_order_relaxed);
            }
            std::fprintf(stderr, "[rainy.logging] %s\n", message);
            std::fflush(stderr);
        } catch (...) {
        }
    }

    rain_fn logging_state::report_format_error() noexcept -> void {
        format_errors_.fetch_add(1, rainy::core::concurrency::memory_order_relaxed);
        report_diagnostic("Log message formatting failed.");
    }
}

namespace rainy::logging {
    logging_system::logging_system() : state_(rainy::core::memory::make_shared<implements::logging_state>()) {
    }

    logging_system::~logging_system() {
        if (state_) {
            state_->shutdown();
        }
    }

    rain_fn logging_system::instance() -> logging_system & {
        static logging_system system;
        return system;
    }

    rain_fn logging_system::configure(const logging_options &options) -> void {
        state_->configure(options);
    }

    rain_fn logging_system::add_appender(shared_ptr<appender> target) -> void {
        state_->add_appender(rainy::utility::move(target));
    }

    rain_fn logging_system::set_level(string_view category, level threshold) -> void {
        state_->set_level(category, threshold);
    }

    rain_fn logging_system::effective_level(string_view category) const -> level {
        return state_->effective_level(category);
    }

    rain_fn logging_system::get_logger(string_view category) -> logger {
        return logger{state_->acquire_logger_state(category, state_)};
    }

    rain_fn logging_system::statistics() const noexcept -> log_statistics {
        return state_->statistics();
    }

    rain_fn logging_system::start() -> void {
        state_->start();
    }

    rain_fn logging_system::flush() -> void {
        state_->flush();
    }

    rain_fn logging_system::shutdown() noexcept -> void {
        if (state_) {
            state_->shutdown();
        }
    }

    rain_fn get_logger(string_view category) -> logger {
        return logging_system::instance().get_logger(category);
    }
}
