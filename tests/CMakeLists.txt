# Keep the standalone benchmark available even when BUILD_TESTING is OFF.
add_executable(rainy_logging_benchmark "${PROJECT_SOURCE_DIR}/extensions/rainy-toolkit/logging/benchmarks/logging_benchmark.cpp")
target_link_libraries(rainy_logging_benchmark PRIVATE rainy-toolkit-logging)

if(BUILD_TESTING)
    target_sources(crazy_greeting_module PRIVATE module_probe.cpp)
    add_executable(crazy_module_runtime_test module_runtime.cpp)
    target_link_libraries(crazy_module_runtime_test PRIVATE Crazy::Runtime)
    target_compile_definitions(crazy_module_runtime_test PRIVATE CRAZY_TEST_MODULE_DIR="$<TARGET_FILE_DIR:crazy_greeting_module>"
        CRAZY_TEST_MODULE_PATH="$<TARGET_FILE:crazy_greeting_module>")
    add_dependencies(crazy_module_runtime_test crazy_greeting_module)
    add_test(NAME crazy.module_runtime COMMAND crazy_module_runtime_test)
    set_tests_properties(crazy.module_runtime PROPERTIES TIMEOUT 30)

    add_executable(rainy_runtime_annotations_test
        "${PROJECT_SOURCE_DIR}/extensions/rainy-toolkit/annotations/tests/runtime_member.cpp")
    target_link_libraries(rainy_runtime_annotations_test PRIVATE rainy-toolkit-annotations)
    add_test(NAME rainy.runtime_annotations COMMAND rainy_runtime_annotations_test)

    add_executable(rainy_external_annotations_test
        "${PROJECT_SOURCE_DIR}/extensions/rainy-toolkit/annotations/tests/external/runtime_consumer.cpp")
    target_include_directories(rainy_external_annotations_test PRIVATE "${PROJECT_SOURCE_DIR}/extensions/rainy-toolkit/annotations/tests/include")
    target_link_libraries(rainy_external_annotations_test PRIVATE rainy-toolkit-annotations)
    add_test(NAME rainy.external_annotations COMMAND rainy_external_annotations_test)

    add_executable(rainy_annotation_marker_test
        "${PROJECT_SOURCE_DIR}/extensions/rainy-toolkit/annotations/tests/marker_host.cpp"
        "${PROJECT_SOURCE_DIR}/extensions/rainy-toolkit/annotations/tests/marker_other_tu.cpp")
    target_include_directories(rainy_annotation_marker_test PRIVATE "${PROJECT_SOURCE_DIR}/extensions/rainy-toolkit/annotations/tests/include")
    target_link_libraries(rainy_annotation_marker_test PRIVATE rainy-toolkit-annotations)
    add_test(NAME rainy.annotation_marker COMMAND rainy_annotation_marker_test)

    add_executable(crazy_bean_resolution_test bean_resolution.cpp)
    target_link_libraries(crazy_bean_resolution_test PRIVATE Crazy::RainyToolkitExtensions)
    add_test(NAME crazy.bean_resolution COMMAND crazy_bean_resolution_test)
    add_executable(crazy_auto_wired_test auto_wired.cpp)
    target_link_libraries(crazy_auto_wired_test PRIVATE Crazy::RainyToolkitExtensions)
    add_test(NAME crazy.auto_wired COMMAND crazy_auto_wired_test)

    add_executable(crazy_configuration_test configuration.cpp)
    target_link_libraries(crazy_configuration_test PRIVATE Crazy::Crazy)
    add_test(NAME crazy.configuration COMMAND crazy_configuration_test)
    set_tests_properties(crazy.configuration PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/config")
    add_executable(crazy_hello_http_test web_hello_smoke.cpp)
    target_include_directories(crazy_hello_http_test PRIVATE "${PROJECT_SOURCE_DIR}")
    target_link_libraries(crazy_hello_http_test PRIVATE Crazy::Web)
    add_test(NAME crazy.hello_world_http COMMAND crazy_hello_http_test)
    set_tests_properties(crazy.hello_world_http PROPERTIES TIMEOUT 20)

    add_executable(crazy_interceptor_test interceptor.cpp)
    target_link_libraries(crazy_interceptor_test PRIVATE Crazy::Web)
    add_test(NAME crazy.interceptor COMMAND crazy_interceptor_test)
    set_tests_properties(crazy.interceptor PROPERTIES TIMEOUT 20)

    add_executable(crazy_duplicate_mapping_test duplicate_mapping.cpp)
    target_link_libraries(crazy_duplicate_mapping_test PRIVATE Crazy::Web)
    add_test(NAME crazy.duplicate_mapping COMMAND crazy_duplicate_mapping_test)

    add_executable(crazy_invalid_path_mapping_test invalid_path_mapping.cpp)
    target_link_libraries(crazy_invalid_path_mapping_test PRIVATE Crazy::Web)
    add_test(NAME crazy.invalid_path_mapping COMMAND crazy_invalid_path_mapping_test)

    add_executable(crazy_duplicate_prefixed_mapping_test duplicate_prefixed_mapping.cpp)
    target_link_libraries(crazy_duplicate_prefixed_mapping_test PRIVATE Crazy::Web)
    add_test(NAME crazy.duplicate_prefixed_mapping COMMAND crazy_duplicate_prefixed_mapping_test)

    add_executable(rainy_logging_test "${PROJECT_SOURCE_DIR}/extensions/rainy-toolkit/logging/tests/logging.cpp")
    target_include_directories(rainy_logging_test PRIVATE "${PROJECT_SOURCE_DIR}/extensions/rainy-toolkit/logging/tests/include")
    target_link_libraries(rainy_logging_test PRIVATE rainy-toolkit-logging)
    add_test(NAME rainy.logging COMMAND rainy_logging_test)

    add_executable(rainy_logging_concurrency_test "${PROJECT_SOURCE_DIR}/extensions/rainy-toolkit/logging/tests/logging_concurrency.cpp")
    target_include_directories(rainy_logging_concurrency_test PRIVATE "${PROJECT_SOURCE_DIR}/extensions/rainy-toolkit/logging/tests/include")
    target_link_libraries(rainy_logging_concurrency_test PRIVATE rainy-toolkit-logging)
    add_test(NAME rainy.logging_concurrency COMMAND rainy_logging_concurrency_test)

    add_executable(rainy_logging_standalone_consumer "${PROJECT_SOURCE_DIR}/extensions/rainy-toolkit/logging/tests/standalone_consumer.cpp")
    target_link_libraries(rainy_logging_standalone_consumer PRIVATE rainy-toolkit-logging)
    add_test(NAME rainy.logging_standalone_consumer COMMAND rainy_logging_standalone_consumer)

    add_executable(crazy_configuration_logging_test logging_configuration.cpp)
    target_include_directories(crazy_configuration_logging_test PRIVATE "${PROJECT_SOURCE_DIR}/extensions/rainy-toolkit/logging/tests/include")
    target_compile_definitions(crazy_configuration_logging_test PRIVATE CRAZY_TEST_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
        CRAZY_TEST_HELLO_PATH="$<TARGET_FILE:crazy_hello>")
    target_link_libraries(crazy_configuration_logging_test PRIVATE Crazy::Crazy)
    add_dependencies(crazy_configuration_logging_test crazy_hello)
    add_test(NAME crazy.logging_configuration COMMAND crazy_configuration_logging_test)
    set_tests_properties(crazy.logging_configuration PROPERTIES TIMEOUT 35)

    get_property(crazy_tests DIRECTORY PROPERTY TESTS)
    list(REMOVE_ITEM crazy_tests crazy.configuration)
    set_tests_properties(${crazy_tests} PROPERTIES WORKING_DIRECTORY "${PROJECT_BINARY_DIR}")
endif()

crazy_copy_runtime_dependencies()
