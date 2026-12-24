# Development

Requirements: CMake 3.21 or newer and a C++23 compiler with standard library support for `std::expected` (GCC or Clang).

Tests use GoogleTest 1.17.0 or newer. If no suitable installation is available, CMake downloads the pinned 1.17.0 archive. GoogleTest is not a library dependency and is not needed when consuming `qstep::qstep` or building with `BUILD_TESTING=OFF`.

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Alternatively, on Ubuntu 26.04 with [mise](https://mise.jdx.dev/) installed, use the same compiler profiles as CI:

```sh
mise run setup  # optional, install system build dependencies on Ubuntu
mise run test   # GCC 15
MISE_ENV=clang mise run test  # Clang 22
MISE_ENV=sanitizer mise run test  # Clang ASan/UBSan
```

The mise profiles use separate build directories (`build/gcc`, `build/clang`, `build/sanitizer`). For a different compiler/platform, use CMake with `CXX` and a fresh build directory.

The header-only CMake target is `qstep::qstep` and the umbrella header is `<qstep/qstep.hpp>`. When included via `add_subdirectory`, qstep does not add its own tests to the parent project.

## Consumer and package checks

```sh
mise run check:consumer  # lightweight add_subdirectory check
mise run check:package  # source, FetchContent, installed and relocated package
```

## Formatting

Use clang-format 22 with the repository's `.clang-format`:

```sh
mise run format
mise run format:check
```

CI checks formatting and can suggest fixes on pull requests from the same repository.

## Performance probes

Run `mise run bench:speed` for the host probe or `mise run bench:size` for the ARM cross-compile and link-only probe (ARM toolchain required). See [benchmarks](../benchmarks/README.md) for a reproducible, standalone host
code-size and timing comparison, including the runtime variant. The probe is
not a library dependency and does not claim embedded target performance.
