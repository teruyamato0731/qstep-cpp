# API reference

All names are in namespace `qstep`, provided by `<qstep/qstep.hpp>`.

## Types

- `method`: `dynamic`, `q_format`, `scaled`, `range`.
- `code_range<Rep>`: aggregate with `min` and `max`, defaulting to
  `std::numeric_limits<Rep>::lowest()` and `max()`.
- `quantizer<Rep, Real = float, Method = method::dynamic>`: validated
  quantizer value type. No default constructor. The dynamic specialization
  accepts the three concrete methods of the same `Rep` and `Real`.
- `error`: error values listed below.

### Supported input types

Supported code representations are the standard signed/unsigned 8-, 16-,
and 32-bit fixed-width integers. Supported real types are IEEE binary32
(`float`) and binary64 (`double`).

## Factories

| Factory | Grid | Result |
| --- | --- | --- |
| `make_q<Rep, Real = float>(fractional_bits, codes = {})` | Power-of-two resolution; nonnegative integral fractional bits | `std::expected<quantizer<Rep, Real, method::q_format>, error>` |
| `make_scaled<Rep, Real>(scale, offset = {}, codes = {})` | Finite positive scale, finite offset | `std::expected<quantizer<Rep, Real, method::scaled>, error>` |
| `make_range<Rep, Real>(low, high, codes = {})` | Increasing finite real endpoints | `std::expected<quantizer<Rep, Real, method::range>, error>` |

For scaled and range factories, omitting `Real` deduces it from the supplied
floating-point arguments, which must have the same type. Specify
`Real = double` explicitly to mix float and double arguments. In all cases
the code endpoints must be strictly increasing. Grid restrictions are
described in the [numerical contract](numerical-contract.md).

## Operations and accessors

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

## Errors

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
Accessors return the scalar directly; conversions return
`std::expected<Rep, error>` (encoding) or `std::expected<Real, error>`
(decoding). See [usage](usage.md) for examples.
