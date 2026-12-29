# Independent rainy-toolkit annotation extension; consumes either the real
# upstream source target or its installed export.
add_library(rainy-toolkit-annotations SHARED sources/registry.cpp)
target_compile_definitions(rainy-toolkit-annotations PRIVATE RAINY_ANNOTATIONS_EXPORTS)
target_compile_features(rainy-toolkit-annotations PUBLIC cxx_std_20)
target_include_directories(rainy-toolkit-annotations PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

if(TARGET rainy-toolkit-core)
    target_link_libraries(rainy-toolkit-annotations PUBLIC rainy-toolkit-core)
elseif(TARGET rainy::rainy-toolkit-core)
    target_link_libraries(rainy-toolkit-annotations PUBLIC rainy::rainy-toolkit-core)
else()
    message(FATAL_ERROR "RuntimeAnnotations requires rainy-toolkit-core.")
endif()
