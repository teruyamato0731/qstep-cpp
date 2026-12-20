# qstep-cpp
A small C++23 library for safe and predictable scalar quantization in embedded systems and robotics.

## Development status

The development infrastructure is available; quantization functionality is not implemented yet.

## Build and test

Requirements: CMake 3.21 or newer and a C++23 compiler with standard library support for `std::expected` (GCC or Clang).

Tests use GoogleTest 1.17.0 or newer. If no suitable installation is available, CMake downloads the pinned 1.17.0 archive. GoogleTest is not a library dependency and is not needed when consuming `qstep::qstep` or building with `BUILD_TESTING=OFF`.

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Alternatively, with [mise](https://mise.jdx.dev/) installed and CMake and a suitable compiler on your PATH:

```sh
mise run test
```

Select another compiler using `CXX` and a fresh build directory (for mise, set `QSTEP_BUILD_DIR`).

The header-only CMake target is `qstep::qstep` and the umbrella header is `<qstep/qstep.hpp>`. When included via `add_subdirectory`, qstep does not add its own tests to the parent project.

To check the standalone consumer:

```sh
cmake -S tests/consumer -B build/consumer
cmake --build build/consumer --parallel
```

## Formatting

Use clang-format 22 with the repository's `.clang-format`:

```sh
mise run format
mise run format:check
```

CI checks formatting and can suggest fixes on pull requests from the same repository.

## License

MIT (see [LICENSE](LICENSE)).
