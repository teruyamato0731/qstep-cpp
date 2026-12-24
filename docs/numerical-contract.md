# Numerical contract

## Shared assumptions

Supported code representations: signed/unsigned 8-, 16-, and 32-bit standard fixed-width integers. Supported real types: IEEE binary32 (`float`) and binary64 (`double`). The grid must fit the real type's exact integer precision and its configured exponent limit. Use the default round-to-nearest-even floating-point environment with gradual underflow. Fast-math and flush-to-zero modes are outside the numerical contract.

Strict encoding accepts the closed decoded endpoint interval; saturation
clamps only finite out-of-range inputs to an endpoint. NaN and infinity
are rejected in both modes. Decoding checks the incoming integer code
against the representation and configured range before narrowing.

## Q-format

`make_q<Rep, Real = float>(F, code_range<Rep> = {})` creates a quantizer with no setters for a nonnegative fractional bit count. It returns `std::expected` and rejects invalid code ranges and unsupported grids. `quantize()` uses a closed decoded endpoint interval and half-away-from-zero rounding. `quantize_saturated()` clamps **finite** out-of-range values; NaN and infinities remain errors. `dequantize()` rejects invalid integer codes before narrowing. All operations are `constexpr` and do not require dynamic allocation, exceptions, or RTTI.

The nominal grid resolution is 2^-F real units per code. This method relies
on binary scaling and accepts only grids meeting the exact integer precision
and exponent restrictions.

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

## Runtime method selection

The dynamic quantizer holds a validated concrete quantizer by value and
delegates to its operations. Its numerical contract is that of the active
concrete method; switching methods does not introduce a different rounding
rule.

See [API reference](api.md) for failures and supported types.
