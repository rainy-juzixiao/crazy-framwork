# Temporary extension target for features intended for rainy-toolkit.
# Keep IoC/DI and reflection work here until the migration is ready.
add_library(crazy_rainy_toolkit_extensions SHARED sources/ioc.cpp)
target_compile_definitions(crazy_rainy_toolkit_extensions PRIVATE CRAZY_IOC_EXPORTS)
add_library(Crazy::RainyToolkitExtensions ALIAS crazy_rainy_toolkit_extensions)
target_compile_features(crazy_rainy_toolkit_extensions PUBLIC cxx_std_20)
target_include_directories(crazy_rainy_toolkit_extensions PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_link_libraries(crazy_rainy_toolkit_extensions PUBLIC ${CRAZY_RAINY_CORE_TARGET} ${CRAZY_RAINY_COLLECTIONS_TARGET})

add_subdirectory(annotations)
add_subdirectory(logging)
target_link_libraries(crazy_rainy_toolkit_extensions PUBLIC rainy-toolkit-annotations)
