# Installation

Requirements: CMake 3.21 or newer and a C++23 compiler with standard library support for `std::expected` (GCC or Clang).

The library is header-only. Include `<qstep/qstep.hpp>` and add the
repository's `include/` directory to the compiler's include search path
if not using CMake.

## CMake source integration

```cmake
add_subdirectory(path/to/qstep-cpp)
target_link_libraries(my_target PRIVATE qstep::qstep)
```

The same target is available through FetchContent. Pin a repository revision
appropriate for your project; the initial release has not been published yet.
When included via `add_subdirectory`, qstep does not add its own tests to the
parent project.

## Installed package

```sh
cmake -S . -B build/install -DBUILD_TESTING=OFF -DQSTEP_INSTALL=ON
cmake --install build/install --prefix "$HOME/.local"
```

```cmake
find_package(qstep 0.1 CONFIG REQUIRED)
target_link_libraries(my_target PRIVATE qstep::qstep)
```

Pass the chosen prefix in `CMAKE_PREFIX_PATH` if necessary. Installation
defaults to enabled only when qstep is the top-level project. It installs
headers, the license and a relocatable CMake package; it introduces no
GoogleTest or compiler flag usage requirements. The package version uses
same-minor compatibility for pre-1.0 releases.

See [development](development.md) for package verification and testing.
