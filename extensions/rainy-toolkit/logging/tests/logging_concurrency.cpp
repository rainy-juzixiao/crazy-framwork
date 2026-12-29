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

#include <chrono>
#include <rainy/core/concurrency/atomic.hpp>
#include <rainy/core/layer.hpp>
#include <rainy/foundation/concurrency/condition_variable.hpp>
#include <rainy/foundation/concurrency/mutex.hpp>
#include <rainy/foundation/concurrency/thread.hpp>

using namespace logging_test;

namespace {
    rain_fn quiet_options() -> logging_options {
        logging_options options;
        options.console_enabled = false;
        return options;
    }

    rain_fn parse_uint(string_view text, unsigned int &value) noexcept -> bool {
        if (text.empty()) {
            return false;
        }
        unsigned int result = 0;
        for (const char ch: text) {
            if (ch < '0' || ch > '9') {
                return false;
            }
            result = result * 10U + static_cast<unsigned int>(ch - '0');
        }
        value = result;
        return true;
    }

    rain_fn parse_produced(string_view text, unsigned int &producer, unsigned int &index) noexcept -> bool {
        if (text.size() < 4 || text[0] != 'p') {
            return false;
        }
        const auto colon = text.find(':');
        if (colon == string_view::npos) {
            return false;
        }
        return parse_uint(text.substr(1, colon - 1), producer) && parse_uint(text.substr(colon + 1), index);
    }

    class gate_appender final : public appender {
    public:
        rain_fn append(const log_record &) -> void override {
            rainy::foundation::concurrency::unique_lock<rainy::foundation::concurrency::mutex> lock(mutex_);
            if (!blocked_) {
                blocked_ = true;
                entered_ = true;
                condition_.notify_all();
                condition_.wait(lock, [this] { return released_; });
            }
        }

        rain_fn flush() -> void override {
        }

        rain_fn wait_entered() -> bool {
            rainy::foundation::concurrency::unique_lock<rainy::foundation::concurrency::mutex> lock(mutex_);
            return condition_.wait_for(lock, std::chrono::seconds(3), [this] { return entered_; });
        }

        rain_fn release() -> void {
            rainy::foundation::concurrency::lock_guard<rainy::foundation::concurrency::mutex> lock(mutex_);
            released_ = true;
            condition_.notify_all();
        }

    private:
        rainy::foundation::concurrency::mutex mutex_;
        rainy::foundation::concurrency::condition_variable condition_;
        bool entered_{false};
        bool blocked_{false};
        bool released_{false};
    };

    class throwing_appender final : public appender {
    public:
        rain_fn append(const log_record &) -> void override {
            throw 7;
        }

        rain_fn flush() -> void override {
            throw 9;
        }
    };

    class reentrant_appender final : public appender {
    public:
        explicit reentrant_appender(logger target) : target_(rainy::utility::move(target)) {
        }

        rain_fn append(const log_record &) -> void override {
            target_.info("reentrant {}", 1);
        }

        rain_fn flush() -> void override {
            target_.info("reentrant flush {}", 2);
        }

    private:
        logger target_;
    };

    rain_fn wait_for_flag(const rainy::core::concurrency::atomic<bool> &flag) -> void {
        for (unsigned int i = 0; i < 3000 && !flag.load(); ++i) {
            rainy::foundation::concurrency::thread::sleep_for(1);
        }
        require(flag.load(), "thread did not set its start flag");
    }

    rain_fn run_producer_mesh(unsigned int producer_count, unsigned int events_per_producer) -> void {
        logging_system system;
        logging_options options = quiet_options();
        options.asynchronous = true;
        options.queue_capacity = 128;
        options.overflow = overflow_policy::block;
        options.root_level = level::trace;
        system.configure(options);
        auto capture = make_shared<capture_appender>(make_pattern_formatter("%m"));
        system.add_appender(capture);
        system.start();
        const auto log = system.get_logger("rainy.logging.concurrent");
        const auto repeated = system.get_logger("rainy.logging.concurrent");
        require(equal(repeated.name(), log.name()), "same category returns the same logger name");
        require(log.enabled(level::debug), "shared category state starts at the configured root level");
        system.set_level("rainy.logging.concurrent", level::info);
        require(system.effective_level("rainy.logging.concurrent") == level::info, "effective_level reflects explicit set_level");
        require(!log.enabled(level::debug), "original logger debug disabled after set_level");
        require(!repeated.enabled(level::debug), "repeated logger debug disabled after set_level");
        const auto fresh = system.get_logger("rainy.logging.concurrent");
        require(!fresh.enabled(level::debug), "fresh logger debug disabled after set_level");

        rainy::foundation::concurrency::thread threads[8];
        for (unsigned int producer = 0; producer < producer_count; ++producer) {
            threads[producer].start([log, producer, events_per_producer] {
                for (unsigned int event = 0; event < events_per_producer; ++event) {
                    log.info("p{}:{}", producer, event);
                }
            });
        }
        for (unsigned int producer = 0; producer < producer_count; ++producer) {
            threads[producer].join();
        }
        system.flush();
        const auto stats = system.statistics();
        const auto total = static_cast<unsigned long long>(producer_count) * events_per_producer;
        require(stats.accepted == total && stats.dropped == 0, "all producer events are accepted under the block policy");
        const auto records = capture->snapshot();
        require(records.size() == total, "the capture appender sees every accepted event");
        const auto lines = capture->line_snapshot();
        require(lines.size() == total, "every record is formatted exactly once");
        rainy::core::collections::vector<unsigned int> next(producer_count);
        for (auto &value: next) {
            value = 0;
        }
        for (std::size_t i = 0; i < records.size(); ++i) {
            unsigned int producer = 0;
            unsigned int index = 0;
            require(parse_produced(view(records[i].message), producer, index), "producer record has a unique p<producer>:<index> id");
            require(producer < producer_count, "producer id is in range");
            require(index == next[producer], "each producer's FIFO order is preserved");
            ++next[producer];
            require(equal(view(lines[i]), view(records[i].message)), "formatted line matches owned message");
        }
        for (unsigned int producer = 0; producer < producer_count; ++producer) {
            require(next[producer] == events_per_producer, "each producer delivered every unique id once");
        }
        system.shutdown();
        require(system.statistics().dropped == 0, "clean shutdown drains without drops");
    }

    rain_fn test_producer_mesh() -> void {
        run_producer_mesh(4, 1500);
        run_producer_mesh(8, 1000);
    }

    rain_fn test_drop_newest_and_warn_block() -> void {
        logging_system system;
        logging_options options = quiet_options();
        options.asynchronous = true;
        options.queue_capacity = 2;
        options.overflow = overflow_policy::drop_newest;
        options.root_level = level::trace;
        system.configure(options);
        auto gate = make_shared<gate_appender>();
        auto capture = make_shared<capture_appender>(make_pattern_formatter("%m"));
        system.add_appender(gate);
        system.add_appender(capture);
        system.start();
        const auto log = system.get_logger("rainy.logging.drop");

        log.info("first");
        require(gate->wait_entered(), "consumer is blocked inside the first append");
        log.info("fill1");
        log.info("fill2");
        log.info("drop_me");
        auto stats = system.statistics();
        require(stats.accepted == 3 && stats.dropped == 1, "drop_newest drops a non-WARN event when the queue is full");

        rainy::core::concurrency::atomic<bool> warn_started{false};
        rainy::core::concurrency::atomic<bool> warn_done{false};
        rainy::foundation::concurrency::thread warn_thread;
        warn_thread.start([log, &warn_started, &warn_done] {
            warn_started.store(true);
            log.warn("warn_pending");
            warn_done.store(true);
        });
        wait_for_flag(warn_started);
        rainy::foundation::concurrency::thread::sleep_for(100);
        require(!warn_done.load(), "WARN blocks instead of being silently dropped when the queue is full");
        require(system.statistics().accepted == 3, "blocked WARN is not accepted before capacity is available");
        gate->release();
        warn_thread.join();
        system.flush();

        stats = system.statistics();
        require(stats.accepted == 4 && stats.dropped == 1, "blocked WARN is accepted after capacity is released");
        const auto records = capture->snapshot();
        require(records.size() == 4, "accepted drop_newest events plus WARN are captured");
        require(equal(view(records[0].message), "first"), "first event order");
        require(equal(view(records[1].message), "fill1"), "fill1 event order");
        require(equal(view(records[2].message), "fill2"), "fill2 event order");
        require(equal(view(records[3].message), "warn_pending"), "WARN is delivered after queued lower levels");
        for (const auto &record: records) {
            require(!equal(view(record.message), "drop_me"), "dropped event never reaches the appender");
        }
        system.shutdown();
    }

    rain_fn test_block_policy_backpressure() -> void {
        logging_system system;
        logging_options options = quiet_options();
        options.asynchronous = true;
        options.queue_capacity = 1;
        options.overflow = overflow_policy::block;
        options.root_level = level::trace;
        system.configure(options);
        auto gate = make_shared<gate_appender>();
        auto capture = make_shared<capture_appender>(make_pattern_formatter("%m"));
        system.add_appender(gate);
        system.add_appender(capture);
        system.start();
        const auto log = system.get_logger("rainy.logging.block");

        log.info("first");
        require(gate->wait_entered(), "consumer entered gate under block policy");
        log.info("queued");
        rainy::core::concurrency::atomic<bool> started{false};
        rainy::core::concurrency::atomic<bool> done{false};
        rainy::foundation::concurrency::thread producer;
        producer.start([log, &started, &done] {
            started.store(true);
            log.info("blocked");
            done.store(true);
        });
        wait_for_flag(started);
        rainy::foundation::concurrency::thread::sleep_for(100);
        require(!done.load(), "block policy blocks a producer when the bounded queue is full");
        require(system.statistics().accepted == 2, "blocked producer has not been accepted yet");
        gate->release();
        producer.join();
        system.flush();
        const auto stats = system.statistics();
        require(stats.accepted == 3 && stats.dropped == 0, "block policy wakes and accepts once capacity frees");
        const auto records = capture->snapshot();
        require(records.size() == 3, "all block policy records delivered");
        require(equal(view(records[2].message), "blocked"), "blocked producer is delivered after earlier events");
        system.shutdown();
    }

    rain_fn test_shutdown_wakes_blocked_producer() -> void {
        logging_system system;
        logging_options options = quiet_options();
        options.asynchronous = true;
        options.queue_capacity = 1;
        options.overflow = overflow_policy::block;
        options.root_level = level::trace;
        system.configure(options);
        auto gate = make_shared<gate_appender>();
        auto capture = make_shared<capture_appender>(make_pattern_formatter("%m"));
        system.add_appender(gate);
        system.add_appender(capture);
        system.start();
        const auto log = system.get_logger("rainy.logging.shutdown");

        log.info("first");
        require(gate->wait_entered(), "consumer entered gate before shutdown");
        log.info("queued");
        rainy::core::concurrency::atomic<bool> started{false};
        rainy::core::concurrency::atomic<bool> done{false};
        rainy::foundation::concurrency::thread producer;
        producer.start([log, &started, &done] {
            started.store(true);
            log.info("blocked");
            done.store(true);
        });
        wait_for_flag(started);
        rainy::foundation::concurrency::thread::sleep_for(100);
        require(!done.load(), "producer is blocked before shutdown");

        rainy::core::concurrency::atomic<bool> shutdown_returned{false};
        rainy::foundation::concurrency::thread shutdown_thread;
        shutdown_thread.start([&system, &shutdown_returned] {
            system.shutdown();
            shutdown_returned.store(true);
        });
        for (unsigned int i = 0; i < 3000 && !done.load(); ++i) {
            rainy::foundation::concurrency::thread::sleep_for(1);
        }
        require(done.load(), "shutdown wakes a producer blocked on a full queue");
        producer.join();
        gate->release();
        shutdown_thread.join();
        require(shutdown_returned.load(), "shutdown returned after joining the consumer");
        const auto stats = system.statistics();
        require(stats.accepted == 2 && stats.dropped == 1, "shutdown rejects the blocked event and counts it dropped");
        require(capture->count() == 2, "shutdown drains the already accepted events");
        const auto before = capture->count();
        log.info("after shutdown");
        require(capture->count() == before, "post-shutdown events are not delivered");
        require(system.statistics().dropped == 2, "post-shutdown drop is counted");
        system.shutdown();
        system.shutdown();
    }

    rain_fn test_flush_barrier(unsigned int queue_capacity) -> void {
        logging_system system;
        logging_options options = quiet_options();
        options.asynchronous = true;
        options.queue_capacity = queue_capacity;
        options.root_level = level::trace;
        system.configure(options);
        auto gate = make_shared<gate_appender>();
        auto capture = make_shared<capture_appender>(make_pattern_formatter("%m"));
        system.add_appender(gate);
        system.add_appender(capture);
        system.start();
        const auto log = system.get_logger("rainy.logging.flush");

        log.info("one");
        require(gate->wait_entered(), "consumer blocked before flush barrier check");
        log.info("two");
        log.info("three");
        rainy::core::concurrency::atomic<bool> flush_done{false};
        rainy::foundation::concurrency::thread flusher;
        flusher.start([&system, &flush_done] {
            system.flush();
            flush_done.store(true);
        });
        rainy::foundation::concurrency::thread::sleep_for(100);
        require(!flush_done.load(), "async flush waits for prior accepted events");
        require(capture->count() == 0, "flush must not return before pending events reach the appender");
        require(capture->flush_calls() == 0, "flush must not call appender flush before pending events");
        gate->release();
        wait_for_flag(flush_done);
        flusher.join();
        require(flush_done.load(), "flush returns after the barrier is processed");
        require(capture->count() == 3, "flush barrier completes all prior accepted events");
        require(capture->flush_calls() >= 1, "flush calls every appender's flush after the barrier");
        system.shutdown();
    }

    rain_fn test_sink_isolation_and_reentrancy() -> void {
        logging_system system;
        system.configure(quiet_options());
        const auto log = system.get_logger("rainy.logging.isolation");
        auto capture = make_shared<capture_appender>();
        auto throwing = make_shared<throwing_appender>();
        auto reentrant = make_shared<reentrant_appender>(log);
        system.add_appender(throwing);
        system.add_appender(reentrant);
        system.add_appender(capture);
        system.start();
        log.info("outer");
        system.flush();
        auto stats = system.statistics();
        require(stats.accepted == 1 && stats.appender_errors >= 2, "throwing append and flush are isolated and counted");
        require(stats.dropped >= 2, "reentrant append and flush calls are rejected and counted");
        require(capture->count() == 1 && capture->flush_calls() == 1, "reentrant sink does not deadlock or block later appenders");
        require(equal(view(capture->snapshot()[0].message), "outer"), "outer record reaches capture");
        log.info("after");
        require(capture->count() == 2, "system continues dispatching after sink failures and reentrancy");
        system.shutdown();
    }

    rain_fn test_async_reentrancy() -> void {
        logging_system system;
        logging_options options = quiet_options();
        options.asynchronous = true;
        options.queue_capacity = 8;
        system.configure(options);
        const auto log = system.get_logger("rainy.logging.async_reentrant");
        auto capture = make_shared<capture_appender>();
        auto reentrant = make_shared<reentrant_appender>(log);
        system.add_appender(reentrant);
        system.add_appender(capture);
        system.start();
        log.info("outer async");
        system.flush();
        require(capture->count() == 1, "reentrant call from consumer thread is rejected without deadlock");
        require(system.statistics().dropped >= 1, "async reentrant call is counted as dropped");
        require(equal(view(capture->snapshot()[0].message), "outer async"), "outer async record is delivered");
        system.shutdown();
    }

    rain_fn test_old_logger_after_system_destroy() -> void {
        auto capture = make_shared<capture_appender>();
        rainy::core::memory::shared_ptr<logger> old;
        {
            logging_system system;
            system.configure(quiet_options());
            system.add_appender(capture);
            system.start();
            old = make_shared<logger>(system.get_logger("rainy.logging.old"));
            old->info("before destroy");
            system.flush();
            require(capture->count() == 1, "old logger emits before system destruction");
        }
        require(capture->count() == 1, "system destruction stops accepting events");
        old->info("after destroy {}", 1);
        old->write(level::info, "after destroy raw");
        require(capture->count() == 1, "old logger stays safe and non-emitting after system destruction");
    }

    class lifetime_probe_appender final : public appender {
    public:
        lifetime_probe_appender(logger owner, rainy::core::concurrency::atomic<bool> &destroyed) :
            owner_(rainy::utility::move(owner)), destroyed_(destroyed) {
        }

        ~lifetime_probe_appender() override {
            destroyed_.store(true);
        }

        rain_fn append(const log_record &) -> void override {
        }

        rain_fn flush() -> void override {
        }

    private:
        logger owner_;
        rainy::core::concurrency::atomic<bool> &destroyed_;
    };

    rain_fn test_sink_ownership_released() -> void {
        for (const bool asynchronous: {false, true}) {
            rainy::core::concurrency::atomic<bool> destroyed{false};
            {
                logging_system system;
                auto options = quiet_options();
                options.asynchronous = asynchronous;
                system.configure(options);
                system.add_appender(make_shared<lifetime_probe_appender>(system.get_logger("sink.owner"), destroyed));
                system.start();
            }
            require(destroyed.load(), "shutdown releases appender ownership even when the appender owns a logger");
        }
    }

    rain_fn test_idempotent_lifecycle() -> void {
        logging_system system;
        system.configure(quiet_options());
        auto capture = make_shared<capture_appender>();
        system.add_appender(capture);
        system.start();
        system.start();
        const auto log = system.get_logger("rainy.logging.lifecycle");
        log.info("one");
        system.flush();
        require(capture->count() == 1, "start is idempotent");
        system.shutdown();
        system.shutdown();
        const auto before = capture->count();
        log.info("after shutdown");
        log.warn("after shutdown warn");
        require(capture->count() == before, "shutdown rejects new events");
        const auto stats = system.statistics();
        require(stats.accepted == 1 && stats.dropped == 2, "post-shutdown events are counted as dropped");
        system.start();
        log.info("after restart attempt");
        require(capture->count() == before, "start after shutdown does not reopen logging");
    }
}

rain_fn main() -> int {
    test_producer_mesh();
    test_drop_newest_and_warn_block();
    test_block_policy_backpressure();
    test_shutdown_wakes_blocked_producer();
    test_flush_barrier(8);
    // Two queued records completely occupy the queue while the first dispatch is blocked.
    test_flush_barrier(2);
    test_sink_isolation_and_reentrancy();
    test_async_reentrancy();
    test_old_logger_after_system_destroy();
    test_sink_ownership_released();
    test_idempotent_lifecycle();
    std::printf("logging concurrency tests passed\n");
    return 0;
}
