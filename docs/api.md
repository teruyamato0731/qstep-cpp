# API reference

[Documentation](README.md) | [Usage](usage.md) | [Numerical contract](numerical-contract.md)

## Contents

- [Types](#types)
- [Supported input types](#supported-input-types)
- [Factories](#factories)
- [Operations and accessors](#operations-and-accessors)
- [Runtime method selection](#runtime-method-selection)
- [Errors](#errors)

All names below are in namespace `qstep`, provided by
[`<qstep/qstep.hpp>`](../include/qstep/qstep.hpp).
Declarations are shown with implementation-only constraints omitted;
the supported types and requirements below still apply.

## Types

```cpp
namespace qstep {

enum class method { dynamic, q_format, scaled, range };

template <class Rep>
struct code_range {
  Rep min = std::numeric_limits<Rep>::lowest();
  Rep max = std::numeric_limits<Rep>::max();
};

template <class Rep, class Real = float, method Method = method::dynamic>
class quantizer;

}  // namespace qstep
```

`code_range<Rep>` specifies inclusive integer endpoints; the default is
the full range of `Rep`. This argument describes the valid integer interval,
not the number of levels. For example, `code_range<std::uint16_t>{.min = 0,
.max = 4095}` represents the 4096 valid codes in a 12-bit protocol. A
quantizer is a validated, copyable and movable value type with no default
constructor. Create a concrete quantizer with
one of the factories. The default method is the dynamic specialization.

## Supported input types

| Role | Supported types |
| --- | --- |
| `Rep` | `std::int8_t`, `std::uint8_t`, `std::int16_t`, `std::uint16_t`, `std::int32_t`, `std::uint32_t` |
| `Real` | IEEE binary32 `float`, IEEE binary64 `double` |
| Encoding input | `float` for a float rule; float or double for a double rule |
| Decoding input / fractional bits | Integral types no wider than 64 bits, excluding bool and character types other than signed/unsigned char |

The encoding constraints prevent accidental integer conversion or
narrowing from double to float. Decode checks the original integer
input before narrowing to `Rep`. A supported type combination does not
guarantee that every grid is valid.

## Factories

```cpp
namespace qstep {

template <class Rep, class Real = float, class F>
[[nodiscard]] constexpr auto make_q(
    F fractional_bits, code_range<Rep> codes = {}) noexcept
    -> std::expected<quantizer<Rep, Real, method::q_format>, error>;

template <class Rep, class Real = void, class Scale, class Offset = Scale>
[[nodiscard]] constexpr auto make_scaled(
    Scale scale, Offset offset = {}, code_range<Rep> codes = {}) noexcept
    -> std::expected<
        quantizer<Rep, std::conditional_t<std::is_void_v<Real>, Scale, Real>,
                  method::scaled>, error>;

template <class Rep, class Real = void, class Low, class High>
[[nodiscard]] constexpr auto make_range(
    Low low, High high, code_range<Rep> codes = {}) noexcept
    -> std::expected<
        quantizer<Rep, std::conditional_t<std::is_void_v<Real>, Low, Real>,
                  method::range>, error>;

}  // namespace qstep
```

| Factory | Parameters |
| --- | --- |
| `make_q` | Nonnegative integral fractional bit count |
| `make_scaled` | Finite positive scale (real units per code), finite offset (real value at code zero; default zero) |
| `make_range` | Increasing finite real endpoints `low`, `high` |

The optional `codes` argument to **every** factory is a `code_range<Rep>`.
For example, `make_scaled<std::uint16_t>(0.125f, -1.0f, {0, 4095})`
restricts the integer interval to 0–4095, with real endpoints −1 and
510.875. The default is the entire range of `Rep`. The code endpoints
must be strictly increasing. See [usage](usage.md#restrict-the-integer-code-range)
for how this affects each method. Every factory validates
the configured grid and returns an error if it cannot support it.
For scaled and range, the default template argument `Real = void`
requests deduction from the floating-point arguments, which must have
the same type. It is not itself a supported real type. Specify
`Real = double` explicitly to mix float and double arguments. See
[numerical contract](numerical-contract.md) for the exact grid restrictions.

## Operations and accessors

All four quantizer specializations provide the following public operations
(`Rep` and `Real` are the quantizer's template parameters):

```cpp
template <class X>
[[nodiscard]] constexpr auto quantize(X x) const noexcept
    -> std::expected<Rep, error>;

template <class X>
[[nodiscard]] constexpr auto quantize_saturated(X x) const noexcept
    -> std::expected<Rep, error>;

template <class I>
[[nodiscard]] constexpr auto dequantize(I code) const noexcept
    -> std::expected<Real, error>;

[[nodiscard]] constexpr auto resolution() const noexcept -> Real;
[[nodiscard]] constexpr auto value_min() const noexcept -> Real;
[[nodiscard]] constexpr auto value_max() const noexcept -> Real;
[[nodiscard]] constexpr auto code_min() const noexcept -> Rep;
[[nodiscard]] constexpr auto code_max() const noexcept -> Rep;
```

| Operation | Result |
| --- | --- |
| `quantize(x)` | Checked integer code; rejects values outside the decoded endpoint interval |
| `quantize_saturated(x)` | Checked integer code; clamps finite out-of-range inputs to an endpoint |
| `dequantize(code)` | Checked real value; rejects invalid codes before narrowing |
| `resolution()` | Nominal real units per code |
| `value_min()`, `value_max()` | Decoded endpoint values |
| `code_min()`, `code_max()` | Allowed integer endpoints |

All conversions use the supported input types above. Both encoding
operations reject NaN and infinity. The conversion operations and
factories return `std::expected`; check the result before dereferencing
or inspect `result.error()` on failure. Accessors return scalars directly.

## Runtime method selection

The dynamic specialization additionally supports conversion and assignment
from any of the three concrete quantizer types with matching `Rep` and
`Real` (the method parameter must not be dynamic).

```cpp
template <class Rep, class Real>
class quantizer<Rep, Real, method::dynamic> {
 public:
  quantizer() = delete;

  constexpr quantizer(const quantizer&) noexcept = default;
  constexpr quantizer(quantizer&&) noexcept = default;
  constexpr auto operator=(const quantizer&) noexcept -> quantizer& = default;
  constexpr auto operator=(quantizer&&) noexcept -> quantizer& = default;

  template <method M>
  constexpr quantizer(const quantizer<Rep, Real, M>& rule) noexcept;

  template <method M>
  constexpr auto operator=(const quantizer<Rep, Real, M>& rule) noexcept
      -> quantizer&;

  // Common operations and accessors above.
};
```

It holds a concrete rule by value; no allocations or invalid default state
are required. Its rounding and validation behavior are the same as the
active concrete rule. Prefer concrete methods when known at compile time
to avoid runtime dispatch and storing all alternatives.

## Errors

```cpp
enum class error {
  invalid_parameters,
  invalid_code_range,
  unsupported_grid,
  non_finite,
  out_of_range,
  invalid_code,
  numeric_failure,
};
```

| Error | Meaning |
| --- | --- |
| `invalid_parameters` | Factory input is invalid (e.g. negative fractional bits, nonpositive scale or invalid real endpoints) |
| `invalid_code_range` | Code endpoints are not strictly increasing |
| `unsupported_grid` | Grid does not meet precision, exponent or spacing constraints |
| `non_finite` | Encoding input is NaN or infinity, including saturation |
| `out_of_range` | Strict encoding input is outside the decoded endpoints |
| `invalid_code` | Decoding input cannot be represented or is outside the allowed codes |
| `numeric_failure` | An intermediate calculation fails the numerical checks |

All factories, conversions and accessors are `constexpr` and `noexcept`.
See [usage](usage.md) for examples.
