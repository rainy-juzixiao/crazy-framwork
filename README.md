# Crazy

Crazy is a C++ application framework inspired by Spring Boot, built on rainy-toolkit.
It aims to simplify application development through annotations, dependency injection,
and a unified application bootstrap.

Crazy is under active development.

## Features

- Annotation-driven IoC and dependency injection.
- HTTP controllers, request mappings, path variables, and interceptors.
- Externalized application configuration and property injection.
- Shared runtime and dynamically loaded application modules.
- Extensible logging and experimental C++26 native annotations.

## Getting started

Crazy uses C++20 by default. Build with CMake and a local rainy-toolkit checkout.

```cpp
#include <crazy/web/application.hpp>

rain_fn main(int argc, char **argv) -> int {
    return crazy::web::application::run(argc, argv);
}
```

See [examples](examples/) for runnable applications and [CMakePresets.json](CMakePresets.json) for build configurations.

## License

[Apache License 2.0](LICENSE.txt).
