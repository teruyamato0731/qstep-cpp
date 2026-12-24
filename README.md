# qstep-cpp

A small C++23 library for safe and predictable scalar quantization in embedded systems and robotics.

## Development status

Q-format, scaled, range, and dynamic quantizers are implemented.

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

## Scaled quantization

`qstep::make_scaled<std::int16_t>(0.125f, -1.0f)` creates a grid with
`value = code * 0.125f - 1.0f`. It uses the same checked encode, finite-only
saturation, and checked decode API. The factory infers `float` or `double`
from the scale and offset; use an explicit `double` to mix those types.
Scale must be finite and positive; offset must be finite. The factory
rejects grids without enough coordinate precision, exponent headroom, or
step size relative to the decoded magnitudes. Decoding rounds the product
and addition separately, including when the caller's build enables FMA.
Unlike Q format, scaled quantization does not guarantee exact reconstruction
or perfect code round-trips for every accepted grid.

## Range quantization

`qstep::make_range<std::uint16_t>(0.0f, 3.3f, {0, 4095})` maps the
specified real endpoints to the specified integer endpoints. The endpoints
are returned exactly as supplied (including signed zero). Interior encoding
uses the relative position within the range and rounds half away from zero
in the **final** code. The integer span is computed before conversion to the
real type, so a small high-valued code range can work even with `float`.
The same precision/finite guards, checked conversion and separately rounded
multiply/add contract apply. Representative grids round-trip in tests; exact
reconstruction or perfect round-trips for all accepted grids are not promised.

## Dynamic quantization

Use the default `qstep::quantizer<Rep, Real>` (`Real = float`) when the
quantization method is selected at runtime. It holds a validated specific
quantizer by value and accepts implicit conversion and assignment from
any of the three specific methods with the same code and real types.

```cpp
auto adc = qstep::make_range<std::uint16_t>(0.0f, 3.3f, {0, 4095});
if (adc) {
  qstep::quantizer<std::uint16_t> generic = *adc;
  const auto code = generic.quantize(1.65f);
  // Check the expected result before use.
}
```

The operations and numerical contracts are identical to the specific
quantizer. No heap, RTTI, exceptions, or invalid default state are needed.

## Common API and error handling

All quantizer types offer the same operations and accessors:

| Operation | Result |
| --- | --- |
| `quantize(x)` | Checked integer code; rejects values outside the decoded endpoint interval |
| `quantize_saturated(x)` | Checked integer code; clamps finite out-of-range inputs to an endpoint |
| `dequantize(code)` | Checked real value; rejects invalid codes before narrowing |
| `resolution()` | Nominal real units per code |
| `value_min()`, `value_max()` | Decoded endpoint values |
| `code_min()`, `code_max()` | Allowed integer endpoints |

The three factories and conversion operations return `std::expected`.
Use `if (result)` before dereferencing or inspect `result.error()` on
failure. Floating-point conversions are intentionally constrained: a float
rule accepts float inputs (e.g. `1.5f`), while a double rule accepts float
or double. There is no implicit narrowing from double to float or
conversion from an integer input for encoding. Decoding accepts integral
code inputs up to 64 bits (excluding bool and character types other than
signed/unsigned char) and checks the representation and configured range.

| Error | Meaning |
| --- | --- |
| `invalid_parameters` | Factory input is invalid (e.g. negative fractional bits, nonpositive scale or invalid real endpoints) |
| `invalid_code_range` | Code endpoints are not strictly increasing |
| `unsupported_grid` | Grid does not meet precision, exponent or spacing constraints |
| `non_finite` | Encoding input is NaN or infinity, including saturation |
| `out_of_range` | Strict encoding input is outside the decoded endpoints |
| `invalid_code` | Decoding input cannot be represented or is outside the allowed codes |
| `numeric_failure` | An intermediate calculation fails the numerical checks |

Use strict encoding to detect sensor values outside the expected range;
use saturation only when clipping is the desired application policy.
Choose a specific quantizer whenever the method is known statically.

## Runnable examples

See [embedded quantization examples](examples/) for a 12-bit ADC voltage
conversion and a signed sensor value transmitted as an integer code. They can
be built without GoogleTest and run on a development computer; no hardware or
transport dependency is required.

## Build and test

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

### Consume via CMake

For a source checkout, use `add_subdirectory` or `FetchContent` and link
`qstep::qstep`. For an installed header-only package:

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

```sh
mise run check:consumer  # lightweight add_subdirectory check
mise run check:package  # source, FetchContent, installed and relocated package
```

## Performance probe

Run `mise run bench:speed` for the host probe or `mise run bench:size` for the ARM cross-compile and link-only probe (ARM toolchain required). See [benchmarks](benchmarks/README.md) for a reproducible, standalone host
code-size and timing comparison, including the runtime variant. The probe is
not a library dependency and does not claim embedded target performance.

## Formatting

Use clang-format 22 with the repository's `.clang-format`:

```sh
mise run format
mise run format:check
```

CI checks formatting and can suggest fixes on pull requests from the same repository.

## License

MIT (see [LICENSE](LICENSE)).
