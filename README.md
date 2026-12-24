<h1 align="center">qstep-cpp</h1>

<p align="center">
  A small C++23 library for safe and predictable scalar quantization in embedded systems and robotics.
</p>

<p align="center">
  <a href="https://github.com/teruyamato0731/qstep-cpp/actions/workflows/ci.yml?query=branch%3Amain"><img src="https://github.com/teruyamato0731/qstep-cpp/actions/workflows/ci.yml/badge.svg?branch=main" alt="CI"></a>
  <a href="https://github.com/teruyamato0731/qstep-cpp/releases/latest"><img src="https://img.shields.io/github/v/release/teruyamato0731/qstep-cpp" alt="Release"></a>
  <a href="LICENSE"><img src="https://img.shields.io/github/license/teruyamato0731/qstep-cpp" alt="MIT License"></a>
  <a href="#requirements"><img src="https://img.shields.io/badge/C%2B%2B-23-blue?logo=cplusplus&amp;logoColor=white" alt="C++23"></a>
</p>

<p align="center">
  <a href="docs/README.md">Documentation</a> |
  <a href="examples/">Examples</a> |
  <a href="benchmarks/README.md">Benchmarks</a> |
  <a href="https://github.com/teruyamato0731/qstep-cpp/releases">Releases</a>
</p>

## Features

- Header-only, with no external library dependencies, dynamic allocation, exceptions, or RTTI requirements.
- Q-format (binary fixed-point), scaled, and endpoint-mapped range quantization.
- Compile-time configuration and conversion where supported, and runtime method selection.
- Checked encoding and decoding via `std::expected`, with explicit finite-only saturation.
- 8-, 16-, and 32-bit signed and unsigned fixed-width integer codes; IEEE binary32 and binary64 real values.

## Requirements

A C++23 compiler and standard library supporting `std::expected`. CMake 3.21+
is required for integration through CMake. See [installation](docs/installation.md)
and the [numerical contract](docs/numerical-contract.md) for details.

## CMake

```cmake
include(FetchContent)
FetchContent_Declare(
    qstep
    GIT_REPOSITORY https://github.com/teruyamato0731/qstep-cpp.git
    GIT_TAG v0.1.0
)
FetchContent_MakeAvailable(qstep)
target_link_libraries(my_target PRIVATE qstep::qstep)
```

See [installation](docs/installation.md) for release archives,
add_subdirectory, and installed CMake packages. Consult the selected release's
documentation when using a pinned tag. GoogleTest is needed only for the
repository's unit tests.

## Quick Start

```cpp
#include <qstep/qstep.hpp>
#include <cstdint>

int main() {
  const auto rule = qstep::make_q<std::int16_t>(8);
  if (!rule) return 1;

  const auto code = rule->quantize(1.5f);  // 384
  if (!code) return 1;

  const auto value = rule->dequantize(*code);  // 1.5f
  return value && *value == 1.5f ? 0 : 1;
}
```

## Quantization methods

| Method | Choose when | Example |
| --- | --- | --- |
| `make_q` | The resolution is a power of two. | [Q-format](examples/q_format.cpp) |
| `make_scaled` | The scale and offset are specified directly. | [12-bit protocol](examples/scaled.cpp) |
| `make_range` | The real and integer endpoints are known, e.g. an ADC. | [ADC](examples/adc.cpp) |
| `quantizer<Rep, Real>` | The method must be selected at runtime. | [Dynamic selection](examples/dynamic.cpp) |

The optional [`code_range<Rep>`](docs/usage.md#restrict-the-integer-code-range)
argument restricts the valid integer interval of any concrete quantizer.

## Documentation

- [Installation](docs/installation.md): CMake integration and requirements.
- [Usage](docs/usage.md): choosing a quantizer, encoding, decoding, and clipping.
- [API reference](docs/api.md): factories, operations, accessors, and errors.
- [Numerical contract](docs/numerical-contract.md): rounding, precision, and floating-point restrictions.
- [Examples](examples/README.md): complete runnable programs for every method and error handling.
- [All documentation](docs/README.md): includes development and performance probes.

## License

MIT (see [LICENSE](LICENSE)).
