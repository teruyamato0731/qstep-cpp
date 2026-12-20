# qstep-cpp

A small C++23 library for safe and predictable scalar quantization in embedded systems and robotics.

## Development status

The Q-format quantizer and its shared numeric safety utilities are implemented. Scaled, range, and dynamic quantizers are planned but **not yet available**.

## Q-format example

```cpp
#include <qstep/qstep.hpp>
#include <cstdint>

const auto config = qstep::make_q<std::int16_t>(8);
if (config) {
  const auto code = config->quantize(1.5f);  // 384
  if (code) {
    const auto value = config->dequantize(*code);  // 1.5f
    // Check the expected result before use.
  }
}
```

`make_q<Rep, Real = float>(F, code_range<Rep> = {})` creates a quantizer with no setters for a nonnegative fractional bit count. It returns `std::expected` and rejects invalid code ranges and unsupported grids. `quantize()` uses a closed decoded endpoint interval and half-away-from-zero rounding. `quantize_saturated()` clamps **finite** out-of-range values; NaN and infinities remain errors. `dequantize()` rejects invalid integer codes before narrowing. All operations are `constexpr` and do not require dynamic allocation, exceptions, or RTTI.

Supported code representations: signed/unsigned 8-, 16-, and 32-bit standard fixed-width integers. Supported real types: IEEE binary32 (`float`) and binary64 (`double`). The grid must fit the real type's exact integer precision and its configured exponent limit. Use the default round-to-nearest-even floating-point environment with gradual underflow. Fast-math and flush-to-zero modes are outside the numerical contract.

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
