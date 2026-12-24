# Usage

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

### Scaled

```cpp
const auto rule = qstep::make_scaled<std::int16_t>(0.125f, -1.0f);
if (rule) {
  const auto code = rule->quantize(1.5f);  // 20
}
```

The arguments are `make_scaled<Rep>(scale, offset = 0, codes = {})`:

- `scale`: real units per integer code (0.125 here).
- `offset`: real value represented by code zero (-1.0 here); defaults to zero.
- `codes`: optional inclusive integer interval (defaults to the full range of `Rep`).

In this example, code 0 represents -1.0, code 1 represents -0.875,
and code 20 represents 1.5. The relation is `value = code * scale + offset`.
Choose this method when a device or protocol defines the scale and bias.
The scale must be positive; the offset can have either sign.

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
outside qstep's scope.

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
NaN and infinity. The [API reference](api.md) lists error values.

For reproducible rounding and grid constraints, see the
[numerical contract](numerical-contract.md).

## Complete examples

See the [embedded quantization examples](../examples/README.md) for a 12-bit
ADC voltage conversion and a signed sensor value transmitted as an integer
code. They simulate values and can be built without GoogleTest; no hardware
or transport dependency is required.
