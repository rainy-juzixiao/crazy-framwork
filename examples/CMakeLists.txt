add_executable(crazy_hello_world hello_world/main.cpp)
add_executable(crazy_configuration configuration/main.cpp)
add_executable(crazy_web_routing web/routing/main.cpp)
# Keep the original executable and all its routes for integration consumers.
add_executable(crazy_hello integration/main.cpp)
foreach(example crazy_hello_world crazy_configuration crazy_web_routing crazy_hello)
    target_include_directories(${example} PRIVATE "${PROJECT_SOURCE_DIR}")
    target_link_libraries(${example} PRIVATE Crazy::Web)
endforeach()

# Experimental native annotation bridge. The shared runtime stays C++20.
option(CRAZY_BUILD_NATIVE_HELLO_WORLD "Build the GCC C++26 native Hello World example" OFF)
if(CRAZY_BUILD_NATIVE_HELLO_WORLD)
    if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "The native Hello World example requires GCC with -freflection support.")
    endif()
    add_executable(crazy_native_hello_world native_annotations/hello_world/main.cpp)
    set_target_properties(crazy_native_hello_world PROPERTIES CXX_STANDARD 26)
    target_compile_options(crazy_native_hello_world PRIVATE -freflection)
    target_link_libraries(crazy_native_hello_world PRIVATE Crazy::Web)
endif()

# Dynamic deployment example: only the independent module is placed in modules/.
add_executable(crazy_modules modules/main.cpp)
target_link_libraries(crazy_modules PRIVATE Crazy::Runtime)
add_library(crazy_greeting_module MODULE modules/sources/greeting_controller.cpp)
target_link_libraries(crazy_greeting_module PRIVATE Crazy::Runtime)
set_target_properties(crazy_modules PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/module_example/$<CONFIG>")
set_target_properties(crazy_greeting_module PROPERTIES OUTPUT_NAME greeting CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/module_example/$<CONFIG>/modules"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/module_example/$<CONFIG>/modules")
if(APPLE)
    # Rainy's module_context recognizes .dylib on Darwin. CMake MODULE defaults to .so.
    set_target_properties(crazy_greeting_module PROPERTIES SUFFIX ".dylib")
endif()
add_dependencies(crazy_modules crazy_greeting_module)
add_custom_command(TARGET crazy_modules POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
    "${CMAKE_CURRENT_SOURCE_DIR}/modules/application.yml" "$<TARGET_FILE_DIR:crazy_modules>/application.yml")

# Standalone C++20 annotation demonstrations pair with the native C++26 sources.
add_executable(crazy_configuration_metadata configuration/annotation_metadata.cpp)
add_executable(crazy_web_routing_metadata web/routing/annotation_metadata.cpp)
add_executable(crazy_annotation_behavior annotation_behavior/main.cpp)
foreach(example crazy_configuration_metadata crazy_web_routing_metadata crazy_annotation_behavior)
    target_include_directories(${example} PRIVATE "${PROJECT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/include")
    target_link_libraries(${example} PRIVATE rainy-toolkit-annotations)
endforeach()

crazy_copy_runtime_dependencies()
