cmake_minimum_required(VERSION 3.22.1)
project(RainyNativeAnnotations LANGUAGES CXX)

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR "This experimental native backend currently uses GCC's -freflection option.")
endif()

include(CheckCXXSourceCompiles)
set(CMAKE_REQUIRED_FLAGS "-std=c++26 -freflection")
check_cxx_source_compiles([=[
#include <meta>
[[= 42]] void annotated(int page) {}
int main() {
  static_assert(std::meta::annotations_of(^^annotated).size() == 1);
  static_assert(std::meta::parameters_of(^^annotated).size() == 1);
}
]=] RAINY_NATIVE_REFLECTION_AVAILABLE)
if(NOT RAINY_NATIVE_REFLECTION_AVAILABLE)
    message(FATAL_ERROR "The selected GCC cannot compile the required native annotation reflection.")
endif()

add_library(rainy-toolkit-native-annotations INTERFACE)
target_include_directories(rainy-toolkit-native-annotations INTERFACE "../include")
target_compile_options(rainy-toolkit-native-annotations INTERFACE -std=c++26 -freflection)

include(CTest)
if(BUILD_TESTING)
    add_executable(rainy_native_annotations_test ../tests/native_reflection.cpp)
    target_link_libraries(rainy_native_annotations_test PRIVATE rainy-toolkit-native-annotations)
    add_test(NAME rainy.native_annotations COMMAND rainy_native_annotations_test)
    add_executable(rainy_external_native_annotations_test ../tests/external/native_consumer.cpp)
    target_include_directories(rainy_external_native_annotations_test PRIVATE "../tests/include")
    target_link_libraries(rainy_external_native_annotations_test PRIVATE rainy-toolkit-native-annotations)
    add_test(NAME rainy.external_native_annotations COMMAND rainy_external_native_annotations_test)
endif()
