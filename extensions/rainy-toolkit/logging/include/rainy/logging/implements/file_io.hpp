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
#ifndef RAINY_LOGGING_IMPLEMENTS_FILE_IO_HPP
#define RAINY_LOGGING_IMPLEMENTS_FILE_IO_HPP

#include <cstddef>
#include <cstdint>
#include <rainy/core/platform.hpp>

namespace rainy::logging::implements {
    // Minimal private abstraction over a positional write operation. It lets
    // the file appender's short-write/error handling be exercised without a
    // special filesystem or a public test hook.
    class file_write_target {
    public:
        virtual ~file_write_target() = default;
        // Writes up to size bytes at offset; returns the number of bytes
        // accepted and sets failed when the underlying operation reports an
        // error or cannot make progress.
        virtual rain_fn write_some(std::uint64_t offset, const void *data, std::size_t size, bool &failed) -> std::size_t = 0;
    };

    // Writes the entire buffer, looping over short writes. Returns the number
    // of bytes written; a value below size indicates failure.
    rain_fn write_all_bytes(file_write_target &target, std::uint64_t offset, const void *data, std::size_t size) -> std::size_t;
}

#endif
