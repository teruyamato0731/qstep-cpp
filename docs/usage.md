# Usage

[Documentation](README.md) | [API reference](api.md) | [Examples](../examples/README.md)

## Contents

- [Why use a checked quantizer?](#why-use-a-checked-quantizer)
- [Choose a quantizer](#choose-a-quantizer)
- [Restrict the integer code range](#restrict-the-integer-code-range)
- [Encoding and decoding safely](#encoding-and-decoding-safely)
- [Real types and precision](#real-types-and-precision)
- [Complete examples](#complete-examples)

## Why use a checked quantizer?

A conversion such as `static_cast<std::int16_t>(value / scale)` truncates
toward zero and has undefined behavior if the truncated value is not
representable in the destination integer type
([C++ floating-integral conversions](https://eel.is/c++draft/conv.fpint)).
Rounding first does not remove the need to check finite values and bounds.
A protocol may also permit fewer integer codes than the storage type:
for example, a 12-bit code uses 0–4095 even when stored in
`std::uint16_t`.

Qstep defines and validates the grid and valid code range once, then
provides checked conversions with a documented nearest-integer rule
(ties away from zero). Strict quantization rejects out-of-range values;
saturating quantization explicitly clamps finite inputs, and both reject
NaN and infinity. The [numerical contract](numerical-contract.md)
describes the floating-point assumptions and precision limits. This
separates real-unit conversion from serialization; qstep does not
choose a byte order or transport format.

## Choose a quantizer

Use a specific quantizer when the method is known at compile time. All
factories validate the grid once and return a `std::expected`.

### Q-format

`qstep::make_q<std::int16_t>(8)` represents real values in units of
2^-8 (1/256) per code. For a simple round trip:

```cpp
const auto rule = qstep::make_q<std::int16_t>(8);
if (rule) {
  const auto code = rule->quantize(1.5f);  // 384
  if (code) {
    const auto value = rule->dequantize(*code);  // 1.5f
    // Check the expected result before use.
  }
}
```

See the complete [Q-format example](../examples/q_format.cpp).

### Scaled

```cpp
const auto rule = qstep::make_scaled<std::int16_t>(0.125f, -1.0f);
if (rule) {
  const auto code = rule->quantize(1.5f);  // 20
}
```

The arguments are `make_scaled<Rep>(scale, offset = 0, codes = {})`:

- `scale`: real units per integer code (0.125 here).
- `offset`: real intercept at code zero (-1.0 here); defaults to zero. Code zero need not be in the permitted code interval.
- `codes`: optional `code_range<Rep>` specifying the minimum and maximum valid integer codes; see [restrict the integer code range](#restrict-the-integer-code-range).

In this example, code 0 represents -1.0, code 1 represents -0.875,
and code 20 represents 1.5. The relation is `value = code * scale + offset`.
Choose this method when a device or protocol defines the scale and bias.
The scale must be positive; the offset can have either sign. See the
[scaled example](../examples/scaled.cpp) for a 12-bit protocol and
[sensor example](../examples/sensor.cpp) for decimal measurement units.

### Range

```cpp
const auto adc = qstep::make_range<std::uint16_t>(0.0f, 3.3f, {0, 4095});
if (adc) {
  const auto voltage = adc->dequantize(2048);
}
```

The arguments are `make_range<Rep>(low, high, codes = {})`: the real lower
and upper endpoints, followed by the optional inclusive integer interval.
Here code 0 maps to 0.0 V and code 4095 maps to 3.3 V.

This maps an ideal 12-bit ADC code interval onto the specified real
endpoints. The physical device's calibration and transfer function are
outside qstep's scope. See the complete [ADC example](../examples/adc.cpp).

### Dynamic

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
See the [dynamic example](../examples/dynamic.cpp) for assignment and
conversion using all three concrete methods.

## Restrict the integer code range

The optional `codes` argument in **all three factories** is a
`qstep::code_range<Rep>`, an inclusive integer interval, not a number of
codes. Its named members are `min` and `max`. By default, both members
use the respective limits of the representation type; the lower endpoint
must be strictly less than the upper endpoint.

For example, a 12-bit device protocol may use only codes 0–4095, even
though the storage type `std::uint16_t` can represent 0–65535:

```cpp
constexpr qstep::code_range<std::uint16_t> codes{
    .min = 0, .max = 4095};

constexpr auto rule =
    qstep::make_scaled<std::uint16_t>(0.125f, -1.0f, codes);
static_assert(rule.has_value());

static_assert(rule->code_min() == 0);
static_assert(rule->code_max() == 4095);
static_assert(rule->value_min() == -1.0f);
static_assert(rule->value_max() == 510.875f);
static_assert(rule->resolution() == 0.125f);
```

The same range can be written inline:
`make_scaled<std::uint16_t>(0.125f, -1.0f, {0, 4095})`.
The scale and offset determine the real endpoints; restricting the codes
does not change the step. In this example, code 0 represents −1, code 20
represents 1.5, and code 4095 represents 510.875.

| Method | Effect of restricting codes |
| --- | --- |
| `make_q(F, codes)` | Keeps the binary step; changes the supported real interval. |
| `make_scaled(scale, offset, codes)` | Keeps scale and offset; changes the supported real interval. |
| `make_range(low, high, codes)` | Keeps the supplied real endpoints; changes the code spacing. |

Strict `quantize` rejects real values outside the resulting decoded
endpoints; `quantize_saturated` clamps finite values to those endpoints.
`dequantize` rejects codes outside the configured interval even when they
fit in `Rep`. Accessors `code_min()` and `code_max()` report the integer
limits; `value_min()`, `value_max()`, and `resolution()` report the real
interval and nominal step.

See the complete [scaled protocol example](../examples/scaled.cpp) and
[API type definition](api.md#types).

## Encoding and decoding safely

The three factories and conversion operations return `std::expected`.
Use `if (result)` before dereferencing or inspect `result.error()` on
failure. Floating-point conversions are intentionally constrained: a float
rule accepts float inputs (e.g. `1.5f`), while a double rule accepts float
or double. There is no implicit narrowing from double to float or
conversion from an integer input for encoding. Decoding accepts integral
code inputs up to 64 bits (excluding bool and character types other than
signed/unsigned char) and checks the representation and configured range.

Use strict encoding to detect sensor values outside the expected range;
use saturation only when clipping is the desired application policy.
Choose a specific quantizer whenever the method is known statically.

Use `quantize_saturated()` only for finite measurements; it still rejects
NaN and infinity. The [API reference](api.md#errors) lists error values.
See the [saturation and errors example](../examples/saturation.cpp) for
strict rejection, finite clipping, invalid incoming codes, non-finite inputs,
and invalid factory arguments.

For reproducible rounding and grid constraints, see the
[numerical contract](numerical-contract.md).

## Real types and precision

`make_q<Rep>` defaults to float, while scaled and range infer the real
type from their arguments. A full 32-bit integer grid may require double
because float cannot represent all its integer coordinates.

```cpp
constexpr auto rule = qstep::make_q<std::uint32_t, double>(8);
static_assert(rule.has_value());
```

The [precision example](../examples/precision.cpp) demonstrates this
restriction, compile-time conversion and explicit double with mixed
float/double arguments. See the [numerical contract](numerical-contract.md)
for the exact grid restrictions.

## Complete examples

The [examples directory](../examples/README.md) contains a standalone
buildable program for each concrete method, runtime assignment,
finite saturation/error handling, and real-type/constexpr use. The
ADC and temperature examples simulate hardware/device inputs; no
hardware or transport dependency is required.
