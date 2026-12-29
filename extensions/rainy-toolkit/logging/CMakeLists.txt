# Independent rainy-toolkit logging extension; consumes either the real
# upstream source targets or their installed exports.
option(RAINY_LOGGING_SHARED "Build the independent logging library as a shared library" OFF)
if(RAINY_LOGGING_SHARED)
    set(RAINY_LOGGING_LIBRARY_TYPE SHARED)
else()
    set(RAINY_LOGGING_LIBRARY_TYPE STATIC)
endif()
add_library(rainy-toolkit-logging ${RAINY_LOGGING_LIBRARY_TYPE}
    sources/formatter.cpp
    sources/appender.cpp
    sources/logger.cpp
    sources/logging_system.cpp)
if(RAINY_LOGGING_SHARED)
    target_compile_definitions(rainy-toolkit-logging PUBLIC RAINY_LOGGING_SHARED PRIVATE RAINY_LOGGING_EXPORTS)
endif()
target_compile_features(rainy-toolkit-logging PUBLIC cxx_std_20)
target_include_directories(rainy-toolkit-logging PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

if(TARGET rainy-toolkit-core)
    set(RAINY_LOGGING_CORE_TARGET rainy-toolkit-core)
elseif(TARGET rainy::rainy-toolkit-core)
    set(RAINY_LOGGING_CORE_TARGET rainy::rainy-toolkit-core)
else()
    message(FATAL_ERROR "Logging requires rainy-toolkit-core.")
endif()

if(TARGET rainy-toolkit-foundation-collections)
    set(RAINY_LOGGING_COLLECTIONS_TARGET rainy-toolkit-foundation-collections)
elseif(TARGET rainy::rainy-toolkit-foundation-collections)
    set(RAINY_LOGGING_COLLECTIONS_TARGET rainy::rainy-toolkit-foundation-collections)
else()
    message(FATAL_ERROR "Logging requires rainy-toolkit-foundation-collections.")
endif()

if(TARGET rainy-toolkit-foundation-io-filesystem)
    set(RAINY_LOGGING_FILESYSTEM_TARGET rainy-toolkit-foundation-io-filesystem)
elseif(TARGET rainy::rainy-toolkit-foundation-io-filesystem)
    set(RAINY_LOGGING_FILESYSTEM_TARGET rainy::rainy-toolkit-foundation-io-filesystem)
else()
    message(FATAL_ERROR "Logging requires rainy-toolkit-foundation-io-filesystem.")
endif()

if(TARGET rainy-toolkit-foundation-concurrency)
    set(RAINY_LOGGING_CONCURRENCY_TARGET rainy-toolkit-foundation-concurrency)
elseif(TARGET rainy::rainy-toolkit-foundation-concurrency)
    set(RAINY_LOGGING_CONCURRENCY_TARGET rainy::rainy-toolkit-foundation-concurrency)
else()
    message(FATAL_ERROR "Logging requires rainy-toolkit-foundation-concurrency.")
endif()

target_link_libraries(rainy-toolkit-logging PUBLIC
    ${RAINY_LOGGING_CORE_TARGET}
    ${RAINY_LOGGING_COLLECTIONS_TARGET}
    ${RAINY_LOGGING_FILESYSTEM_TARGET}
    ${RAINY_LOGGING_CONCURRENCY_TARGET})
