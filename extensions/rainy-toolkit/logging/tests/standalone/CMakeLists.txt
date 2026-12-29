cmake_minimum_required(VERSION 3.22.1)

# Standalone consumer of the Rainy logging extension. This project uses only
# rainy-toolkit (read-only, built from source) and the logging extension; it
# never configures or includes Crazy.
project(RainyLoggingStandaloneConsumer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# rainy-toolkit's Win32 I/O uses qualified max() calls; keep windows.h from
# replacing them with a function-like macro. This does not modify the toolkit.
if(WIN32)
    add_compile_definitions(NOMINMAX)
endif()

set(RAINY_TOOLKIT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../../../../../rainy-toolkit" CACHE PATH
    "Local rainy-toolkit source checkout")
if(NOT EXISTS "${RAINY_TOOLKIT_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR "Local rainy-toolkit checkout not found: ${RAINY_TOOLKIT_ROOT}")
endif()

set(RAINY_ENABLE_TESTING OFF)
set(RAINY_BUILD_WITH_DYNAMIC OFF)
set(RAINY_USE_CXX26_REFLECTION_TS OFF)
set(RAINY_SIMD_ISA "none" CACHE STRING "rainy-toolkit SIMD ISA")
add_subdirectory("${RAINY_TOOLKIT_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/rainy-toolkit" EXCLUDE_FROM_ALL)

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/../.." "${CMAKE_CURRENT_BINARY_DIR}/logging")

add_executable(rainy_logging_standalone_consumer ../standalone_consumer.cpp)
target_link_libraries(rainy_logging_standalone_consumer PRIVATE rainy-toolkit-logging)

add_executable(rainy_logging_test ../logging.cpp)
target_include_directories(rainy_logging_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_link_libraries(rainy_logging_test PRIVATE rainy-toolkit-logging)

add_executable(rainy_logging_concurrency_test ../logging_concurrency.cpp)
target_include_directories(rainy_logging_concurrency_test PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../include")
target_link_libraries(rainy_logging_concurrency_test PRIVATE rainy-toolkit-logging)

add_executable(rainy_logging_benchmark ../../benchmarks/logging_benchmark.cpp)
target_link_libraries(rainy_logging_benchmark PRIVATE rainy-toolkit-logging)

enable_testing()
add_test(NAME rainy.logging.standalone_consumer COMMAND rainy_logging_standalone_consumer)
add_test(NAME rainy.logging COMMAND rainy_logging_test)
add_test(NAME rainy.logging_concurrency COMMAND rainy_logging_concurrency_test)
