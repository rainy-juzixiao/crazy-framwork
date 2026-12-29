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
// Release-mode microbenchmark for the Rainy logging fast paths and bounded
// asynchronous queue. Console I/O is never part of a measured sink.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <rainy/core/collections/vector.hpp>
#include <rainy/core/concurrency/atomic.hpp>
#include <rainy/core/memory/shared_ptr.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/foundation/concurrency/thread.hpp>
#include <rainy/logging/logging.hpp>

namespace {
    constexpr unsigned long long total_iterations = 1000000ULL;

    class empty_appender final : public rainy::logging::appender {
    public:
        rain_fn append(const rainy::logging::log_record &) -> void override {
            ++appended;
        }

        rain_fn flush() -> void override {
            ++flushes;
        }

        unsigned long long appended{0};
        unsigned long long flushes{0};
    };

    struct measurement {
        const char *scenario;
        unsigned int producers;
        unsigned long long iterations;
        double throughput;
        double p50_us;
        double p95_us;
        double p99_us;
        unsigned int queue_capacity;
        unsigned long long dropped;
        unsigned long long accepted;
    };

    rain_fn percentile_us(const rainy::core::collections::vector<unsigned long long> &sorted, double fraction) -> double {
        if (sorted.empty()) {
            return 0.0;
        }
        std::size_t index = static_cast<std::size_t>(fraction * static_cast<double>(sorted.size()));
        if (index >= sorted.size()) {
            index = sorted.size() - 1;
        }
        return static_cast<double>(sorted[index]) / 1000.0;
    }

    rain_fn sort_samples(rainy::core::collections::vector<unsigned long long> &samples) -> void {
        // Shell sort is used here instead of Rainy's introsort: the upstream
        // sort did not terminate reliably on this duplicate-heavy benchmark
        // input. The upstream code is not modified.
        for (std::size_t gap = samples.size() / 2; gap > 0; gap /= 2) {
            for (std::size_t i = gap; i < samples.size(); ++i) {
                const unsigned long long value = samples[i];
                std::size_t j = i;
                while (j >= gap && samples[j - gap] > value) {
                    samples[j] = samples[j - gap];
                    j -= gap;
                }
                samples[j] = value;
            }
        }
    }

    rain_fn finish(const char *scenario, unsigned int producers, unsigned long long iterations, double seconds,
                   rainy::core::collections::vector<unsigned long long> &samples, unsigned int queue_capacity,
                   const rainy::logging::log_statistics &stats) -> measurement {
        sort_samples(samples);
        measurement result;
        result.scenario = scenario;
        result.producers = producers;
        result.iterations = iterations;
        result.throughput = seconds > 0.0 ? static_cast<double>(iterations) / seconds : 0.0;
        result.p50_us = percentile_us(samples, 0.50);
        result.p95_us = percentile_us(samples, 0.95);
        result.p99_us = percentile_us(samples, 0.99);
        result.queue_capacity = queue_capacity;
        result.dropped = stats.dropped;
        result.accepted = stats.accepted;
        return result;
    }

    rain_fn run_filtered_debug() -> measurement {
        rainy::logging::logging_system system;
        rainy::logging::logging_options options;
        options.console_enabled = false;
        options.root_level = rainy::logging::level::info;
        system.configure(options);
        auto sink = rainy::core::memory::make_shared<empty_appender>();
        system.add_appender(sink);
        system.start();
        const auto log = system.get_logger("benchmark.filtered");
        rainy::core::collections::vector<unsigned long long> samples;
        samples.reserve(total_iterations);
        const auto begin = std::chrono::steady_clock::now();
        for (unsigned long long i = 0; i < total_iterations; ++i) {
            const auto start = std::chrono::steady_clock::now();
            log.debug("filtered debug value {} and {}", i, i + 1ULL);
            const auto stop = std::chrono::steady_clock::now();
            samples.push_back(
                static_cast<unsigned long long>(std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count()));
        }
        const auto end = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(end - begin).count();
        system.flush();
        const auto stats = system.statistics();
        if (stats.accepted != 0 || stats.dropped != 0 || sink->appended != 0) {
            std::fprintf(stderr, "filtered DEBUG unexpectedly reached dispatch\n");
            std::exit(1);
        }
        const auto result = finish("filtered_debug", 1, total_iterations, seconds, samples, 0, stats);
        system.shutdown();
        return result;
    }

    rain_fn run_sync_empty_sink() -> measurement {
        rainy::logging::logging_system system;
        rainy::logging::logging_options options;
        options.console_enabled = false;
        options.root_level = rainy::logging::level::trace;
        system.configure(options);
        auto sink = rainy::core::memory::make_shared<empty_appender>();
        system.add_appender(sink);
        system.start();
        const auto log = system.get_logger("benchmark.sync");
        rainy::core::collections::vector<unsigned long long> samples;
        samples.reserve(total_iterations);
        const auto begin = std::chrono::steady_clock::now();
        for (unsigned long long i = 0; i < total_iterations; ++i) {
            const auto start = std::chrono::steady_clock::now();
            log.info("sync empty sink {}", i);
            const auto stop = std::chrono::steady_clock::now();
            samples.push_back(
                static_cast<unsigned long long>(std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count()));
        }
        const auto end = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(end - begin).count();
        system.flush();
        const auto stats = system.statistics();
        if (stats.accepted != total_iterations || sink->appended != total_iterations) {
            std::fprintf(stderr, "sync empty sink did not receive every event\n");
            std::exit(1);
        }
        const auto result = finish("sync_empty_sink", 1, total_iterations, seconds, samples, 0, stats);
        system.shutdown();
        return result;
    }

    rain_fn run_async_empty_sink(unsigned int producers) -> measurement {
        rainy::logging::logging_system system;
        rainy::logging::logging_options options;
        options.console_enabled = false;
        options.root_level = rainy::logging::level::trace;
        options.asynchronous = true;
        options.queue_capacity = 4096;
        options.overflow = rainy::logging::overflow_policy::block;
        system.configure(options);
        auto sink = rainy::core::memory::make_shared<empty_appender>();
        system.add_appender(sink);
        system.start();
        const auto log = system.get_logger("benchmark.async");

        rainy::core::collections::vector<rainy::core::collections::vector<unsigned long long>> thread_samples;
        thread_samples.resize(producers);
        const unsigned long long per_producer = total_iterations / producers;
        const unsigned long long remainder = total_iterations % producers;

        rainy::core::concurrency::atomic<unsigned int> ready{0};
        rainy::core::concurrency::atomic<bool> go{false};
        rainy::foundation::concurrency::thread workers[8];
        for (unsigned int producer = 0; producer < producers; ++producer) {
            const unsigned long long count = per_producer + (producer < remainder ? 1ULL : 0ULL);
            thread_samples[producer].reserve(static_cast<std::size_t>(count));
            workers[producer].start([log, producer, count, &ready, &go, &thread_samples] {
                auto &samples = thread_samples[producer];
                ready.fetch_add(1, rainy::core::concurrency::memory_order_release);
                while (!go.load(rainy::core::concurrency::memory_order_acquire)) {
                    rainy::foundation::concurrency::thread::sleep_for(1);
                }
                for (unsigned long long i = 0; i < count; ++i) {
                    const auto start = std::chrono::steady_clock::now();
                    log.info("async empty sink {} {}", producer, i);
                    const auto stop = std::chrono::steady_clock::now();
                    samples.push_back(
                        static_cast<unsigned long long>(std::chrono::duration_cast<std::chrono::nanoseconds>(stop - start).count()));
                }
            });
        }
        while (ready.load(rainy::core::concurrency::memory_order_acquire) < producers) {
            rainy::foundation::concurrency::thread::sleep_for(1);
        }
        const auto begin = std::chrono::steady_clock::now();
        go.store(true, rainy::core::concurrency::memory_order_release);
        for (unsigned int producer = 0; producer < producers; ++producer) {
            workers[producer].join();
        }
        const auto end = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(end - begin).count();
        system.flush();
        const auto stats = system.statistics();
        if (stats.accepted != total_iterations || sink->appended != total_iterations || stats.dropped != 0) {
            std::fprintf(stderr, "async empty sink did not receive every event\n");
            std::exit(1);
        }
        rainy::core::collections::vector<unsigned long long> samples;
        samples.reserve(total_iterations);
        for (unsigned int producer = 0; producer < producers; ++producer) {
            for (const auto sample: thread_samples[producer]) {
                samples.push_back(sample);
            }
        }
        const auto result = finish("async_empty_sink", producers, total_iterations, seconds, samples, options.queue_capacity, stats);
        system.shutdown();
        return result;
    }

    rain_fn print_header() -> void {
        std::printf("scenario,producers,iterations,throughput_ops_per_sec,p50_submit_us,p95_submit_us,p99_submit_us,"
                    "queue_capacity,dropped,accepted\n");
    }

    rain_fn print_result(const measurement &result) -> void {
        std::printf("%s,%u,%llu,%.0f,%.3f,%.3f,%.3f,%u,%llu,%llu\n", result.scenario, result.producers, result.iterations,
                    result.throughput, result.p50_us, result.p95_us, result.p99_us, result.queue_capacity, result.dropped,
                    result.accepted);
        std::fflush(stdout);
    }
}

rain_fn main() -> int {
    print_header();
    print_result(run_filtered_debug());
    print_result(run_sync_empty_sink());
    print_result(run_async_empty_sink(1));
    print_result(run_async_empty_sink(4));
    print_result(run_async_empty_sink(8));
    std::fflush(stdout);
    return 0;
}
