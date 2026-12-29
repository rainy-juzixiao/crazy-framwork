cmake_minimum_required(VERSION 3.22.1)

project(Crazy VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT ((WIN32 AND MSVC) OR (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND CMAKE_CXX_COMPILER_ID MATCHES "^(GNU|Clang)$")
    OR (CMAKE_SYSTEM_NAME STREQUAL "Darwin" AND CMAKE_CXX_COMPILER_ID MATCHES "^(AppleClang|Clang)$")))
    message(FATAL_ERROR "Crazy supports MSVC on Windows, GCC/Clang on Linux, and AppleClang/Clang on macOS.")
endif()

# rainy-toolkit's Win32 I/O uses qualified max() calls; keep windows.h from
# replacing them with a function-like macro. This applies to Crazy's build tree
# only and does not modify the toolkit checkout.
if(WIN32)
    add_compile_definitions(NOMINMAX)
endif()

# Crazy always depends on the real rainy-toolkit core.
set(RAINY_TOOLKIT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../rainy-toolkit" CACHE PATH
    "Local rainy-toolkit source checkout")
option(CRAZY_USE_INSTALLED_RAINY_TOOLKIT "Use an installed rainy-toolkit package instead of the local checkout" OFF)

if(CRAZY_USE_INSTALLED_RAINY_TOOLKIT)
    find_package(rainy-toolkit CONFIG REQUIRED)
    set(CRAZY_RAINY_CORE_TARGET rainy::rainy-toolkit-core)
    set(CRAZY_RAINY_COLLECTIONS_TARGET rainy::rainy-toolkit-foundation-collections)
    set(CRAZY_RAINY_HTTP_TARGET rainy::rainy-toolkit-networking-http)
    set(CRAZY_RAINY_WILLOW_TARGET rainy::rainy-toolkit-foundation-willow)
    set(CRAZY_RAINY_FILESYSTEM_TARGET rainy::rainy-toolkit-foundation-io-filesystem)
    set(CRAZY_RAINY_OS_TARGET rainy::rainy-toolkit-foundation-os)
    foreach(target ${CRAZY_RAINY_CORE_TARGET} ${CRAZY_RAINY_HTTP_TARGET} ${CRAZY_RAINY_WILLOW_TARGET}
        ${CRAZY_RAINY_FILESYSTEM_TARGET} ${CRAZY_RAINY_OS_TARGET})
        get_target_property(kind ${target} TYPE)
        if(kind STREQUAL "STATIC_LIBRARY")
            message(FATAL_ERROR "Crazy runtime requires shared rainy-toolkit libraries: ${target}")
        endif()
    endforeach()
else()
    if(NOT EXISTS "${RAINY_TOOLKIT_ROOT}/CMakeLists.txt")
        message(FATAL_ERROR "Local rainy-toolkit checkout not found: ${RAINY_TOOLKIT_ROOT}")
    endif()

    # Build outside the toolkit checkout, using the selected toolchain.
    # Only targets needed by Crazy are built: upstream core and HTTP dependencies.
    set(RAINY_ENABLE_TESTING OFF)
    set(RAINY_BUILD_WITH_DYNAMIC ON)
    set(RAINY_USE_CXX26_REFLECTION_TS OFF)
    set(RAINY_SIMD_ISA "none" CACHE STRING "rainy-toolkit SIMD ISA")
    add_subdirectory("${RAINY_TOOLKIT_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/rainy-toolkit" EXCLUDE_FROM_ALL)
    set(CRAZY_RAINY_CORE_TARGET rainy-toolkit-core)
    set(CRAZY_RAINY_COLLECTIONS_TARGET rainy-toolkit-foundation-collections)
    set(CRAZY_RAINY_HTTP_TARGET rainy-toolkit-networking-http)
    set(CRAZY_RAINY_WILLOW_TARGET rainy-toolkit-foundation-willow)
    set(CRAZY_RAINY_FILESYSTEM_TARGET rainy-toolkit-foundation-io-filesystem)
    set(CRAZY_RAINY_OS_TARGET rainy-toolkit-foundation-os)
endif()
set(RAINY_LOGGING_SHARED ON)
add_subdirectory(extensions/rainy-toolkit)

# One shared runtime owns Crazy registries, including Web and configuration.
add_library(crazy-runtime SHARED sources/runtime/registry.cpp sources/runtime/modules.cpp sources/web/interceptor.cpp)
add_library(Crazy::Runtime ALIAS crazy-runtime)
target_compile_definitions(crazy-runtime PRIVATE CRAZY_RUNTIME_EXPORTS)
target_compile_features(crazy-runtime PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(crazy-runtime PUBLIC /Zc:__cplusplus)
endif()
target_include_directories(crazy-runtime PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(crazy-runtime PUBLIC Crazy::RainyToolkitExtensions rainy-toolkit-logging
    ${CRAZY_RAINY_WILLOW_TARGET} ${CRAZY_RAINY_FILESYSTEM_TARGET} ${CRAZY_RAINY_HTTP_TARGET} ${CRAZY_RAINY_OS_TARGET})

# Preserve the existing consumer target names without another runtime instance.
add_library(crazy INTERFACE)
add_library(Crazy::Crazy ALIAS crazy)
target_link_libraries(crazy INTERFACE Crazy::Runtime)
add_library(crazy_web INTERFACE)
add_library(Crazy::Web ALIAS crazy_web)
target_link_libraries(crazy_web INTERFACE Crazy::Runtime)

# Windows executables must find the shared runtime and transitive Rainy DLLs.
# Call from the directory that declares the executable targets.
function(crazy_copy_runtime_dependencies)
    if(WIN32)
        get_property(targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
        foreach(target IN LISTS targets)
            get_target_property(kind ${target} TYPE)
            if(kind STREQUAL "EXECUTABLE")
                add_custom_command(TARGET ${target} POST_BUILD
                    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:${target}> $<TARGET_FILE_DIR:${target}>
                    COMMAND_EXPAND_LISTS)
            endif()
        endforeach()
    endif()
endfunction()

# Retain existing executable paths after reorganizing the build definitions.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")

include(CTest)
add_subdirectory(examples)
add_subdirectory(tests)
