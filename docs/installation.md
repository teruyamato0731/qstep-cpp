# Installation

[Documentation](README.md)

## Contents

- [Requirements](#requirements)
- [FetchContent](#fetchcontent)
- [add_subdirectory](#add_subdirectory)
- [find_package and installation](#find_package-and-installation)
- [CMake options](#cmake-options)
- [Direct headers](#direct-headers)
- [Embedded projects](#embedded-projects)

All CMake integration methods provide the header-only interface target
`qstep::qstep`, propagate C++23, and need no GoogleTest, benchmark libraries,
development warning flags or sanitizer flags. Direct inclusion of the
public header is also possible.

## Requirements

- A C++23 compiler and standard library supporting `std::expected`,
  `std::variant` and constexpr operations used by the public interface.
- CMake 3.21 or newer for CMake integration.
- IEEE 754 binary32 and binary64 for the supported real types, and the
  corresponding standard fixed-width integer types for code representations.

The following toolchains have been tested; these are not minimum
supported compiler versions.

| Compiler | Standard | Verification |
| --- | --- | --- |
| GCC 15 | C++23 | Host tests, package integration |
| Clang 22 | C++23 | Host tests, package integration, ASan/UBSan |
| ARM GCC 14.2.1 (arm-none-eabi) | C++23 | Cortex-M0+ and Cortex-M4F compile/link probes |

Host tests use libstdc++. The floating-point environment must use
round-to-nearest-even and gradual underflow. Fast-math and flush-to-zero
are outside the [numerical contract](numerical-contract.md). libc++, MSVC,
macOS, other architectures, and the minimum CMake version have not been
independently verified.

## FetchContent

Use a pinned Git revision. No release tag has been published yet;
the example below uses an existing main-branch revision. Access to the
repository is required while it is private.

```cmake
include(FetchContent)
FetchContent_Declare(
    qstep
    GIT_REPOSITORY https://github.com/teruyamato0731/qstep-cpp.git
    GIT_TAG 9fef50077c436878e4145f23fe74b6be4423b5ab
)
FetchContent_MakeAvailable(qstep)
target_link_libraries(your_target PRIVATE qstep::qstep)
```

When release tags become available, pin the desired release instead
and consult that revision's documentation. For local/offline sources,
use the next method.

## add_subdirectory

For a local checkout or vendored copy:

```cmake
add_subdirectory(path/to/qstep-cpp)
target_link_libraries(your_target PRIVATE qstep::qstep)
```

qstep does not add its own tests or examples to the parent project.
Installation rules are also disabled by default when used as a dependency.

## find_package and installation

From the qstep source directory, install only the headers and CMake
package files:

```sh
cmake -S . -B build/install -DBUILD_TESTING=OFF -DQSTEP_INSTALL=ON
cmake --install build/install --prefix "$HOME/.local"
```

No compilation is needed. The installation contains the public headers,
the license, and a relocatable CMake package. In an independent consumer:

```cmake
find_package(qstep 0.1 CONFIG REQUIRED)
target_link_libraries(your_target PRIVATE qstep::qstep)
```

If the prefix is not already found by CMake, configure the consumer with:

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/.local"
cmake --build build --parallel
```

The project's CMake package version is currently 0.1.0; it is not a
published release. The package uses same-minor version compatibility,
so a 0.1 package does not satisfy a 0.2 request. Package compatibility
does not establish the application's quantization-grid compatibility.

## CMake options

| Option | Default | Purpose |
| --- | --- | --- |
| `BUILD_TESTING` | ON at top level | Build tests (requires GoogleTest) and examples |
| `QSTEP_BUILD_EXAMPLES` | OFF at top level | Build examples even when tests are disabled |
| `QSTEP_INSTALL` | ON standalone; OFF as a dependency | Install headers, license and CMake package |

Tests and examples are only added when qstep is the top-level project.
See [development](development.md) for build, test and package verification.

## Direct headers

Add the repository's `include/` directory to your compiler include path
(e.g. `-I/path/to/qstep-cpp/include`), select C++23 or newer, and include
`<qstep/qstep.hpp>`. No generated files, separately compiled qstep library,
or development dependencies are required.

## Embedded projects

Use the header directly or link `qstep::qstep` in the existing firmware
project. No HAL, RTOS, board support, startup code or toolchain file is
supplied. Select the appropriate CPU/FPU flags, linker settings and
runtime libraries for your hardware and ABI. The target standard library
must meet the C++23 and floating-point requirements above.

CI verifies representative Cortex-M0+ software floating-point and
Cortex-M4F single-precision hard-float configurations with exceptions
and RTTI disabled, including constexpr contracts and minimal link-only
probes. Compiler-provided software floating-point routines and, for
dynamic quantizers, a compiler-generated `memcpy` may still be needed.
No specific board, bootable firmware, hardware execution, target timing,
or final firmware flash/RAM usage is guaranteed.

See [ARM probes](../benchmarks/README.md#cortex-m-cross-compilation)
and [numerical contract](numerical-contract.md) for the measured scope.
