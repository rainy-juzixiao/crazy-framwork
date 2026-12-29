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
// Standalone Rainy logging consumer: this target links only rainy-toolkit-logging
// and includes no host framework header or target.
#include <cstdio>
#include <cstdlib>
#include <rainy/core/collections/vector.hpp>
#include <rainy/core/layer.hpp>
#include <rainy/core/platform.hpp>
#include <rainy/core/text/format.hpp>
#include <rainy/logging/logging.hpp>

namespace {
    class standalone_capture final : public rainy::logging::appender {
    public:
        rain_fn append(const rainy::logging::log_record &record) -> void override {
            messages.push_back(record.message);
        }

        rain_fn flush() -> void override {
            ++flushes;
        }

        rainy::core::collections::vector<rainy::core::text::string> messages;
        unsigned int flushes{0};
    };

    rain_fn require(bool condition, const char *message) -> void {
        if (!condition) {
            std::fprintf(stderr, "standalone consumer failed: %s\n", message);
            std::fflush(stderr);
            std::exit(1);
        }
    }
}

rain_fn main() -> int {
    rainy::logging::logging_system system;
    rainy::logging::logging_options options;
    options.console_enabled = false;
    options.root_level = rainy::logging::level::info;
    system.configure(options);

    auto capture = rainy::core::memory::make_shared<standalone_capture>();
    system.add_appender(capture);
    system.start();
    const auto log = system.get_logger("rainy.logging.standalone");
    log.debug("filtered {}", 1);
    log.info("standalone {}", 42);
    log.write(rainy::logging::level::warn, "raw {} text");
    system.flush();

    require(capture->messages.size() == 2, "only enabled records are delivered");
    require(capture->messages[0] == "standalone 42", "Rainy format arguments are applied");
    require(capture->messages[1] == "raw {} text", "write keeps raw message text");
    require(capture->flushes >= 1, "flush reaches the appender");
    const auto stats = system.statistics();
    require(stats.accepted == 2 && stats.dropped == 0, "standalone statistics are exact");
    require(log.enabled(rainy::logging::level::info) && !log.enabled(rainy::logging::level::debug),
            "standalone logger filtering works");
    system.shutdown();
    std::printf("standalone Rainy logging consumer passed\n");
    return 0;
}
