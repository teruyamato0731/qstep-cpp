# Quantization examples

These host-run examples use the same checked, allocation-free scalar API that
can be used in a microcontroller. They simulate the input values, not a real ADC
peripheral, sensor, transport or packet framing implementation.

| Example | Method | Demonstration |
| --- | --- | --- |
| [`q_format.cpp`](q_format.cpp) | `make_q` | Exact binary scaling, custom code endpoints, resolution/accessors, compile-time midpoint rounding. |
| [`scaled.cpp`](scaled.cpp) | `make_scaled` | Nonzero offset, designated `code_range` for a 12-bit protocol, default vs restricted range. |
| [`adc.cpp`](adc.cpp) | `make_range` | Convert a 12-bit ADC code to voltage using explicit real/code endpoints; reject an invalid wide register value before narrowing. |
| [`sensor.cpp`](sensor.cpp) | `make_scaled` | Encode a signed temperature to a compact hundredths-of-a-degree integer, decode, and reject both invalid measurements and invalid received codes. |
| [`dynamic.cpp`](dynamic.cpp) | `quantizer<Rep, Real>` | Own a validated rule and switch between all three concrete methods. |
| [`saturation.cpp`](saturation.cpp) | `quantize_saturated`, `std::expected` | Strict vs finite saturation, non-finite rejection, code validation and factory errors. |
| [`precision.cpp`](precision.cpp) | `Real`, `constexpr` | Full 32-bit grid requires double; explicit double deduction and compile-time round trip. |

For an ideal ADC with a 3.3 V full-scale input, code 2048 corresponds to
approximately 1.650403 V, with a code spacing of 3.3/4095 V. Real ADC transfer
functions, calibration and measurement uncertainty depend on the device.
The example maps the configured endpoints; it does not model converter
offset, gain error or quantization noise of a particular sensor.

The temperature code is simply a signed 16-bit integer using an agreed scale
of 0.01 °C/code. Both endpoints must agree on the range, scale, offset, and
code representation. qstep does not define a wire byte order, framing or
serialization format. The floating result is approximate; only the integer
code is transmitted by the surrounding protocol.

Build the examples without downloading GoogleTest:

```sh
cmake -S . -B build/examples -DBUILD_TESTING=OFF -DQSTEP_BUILD_EXAMPLES=ON
cmake --build build/examples --parallel
./build/examples/examples/qstep_q_format
./build/examples/examples/qstep_scaled
./build/examples/examples/qstep_adc
./build/examples/examples/qstep_sensor
./build/examples/examples/qstep_dynamic
./build/examples/examples/qstep_saturation
./build/examples/examples/qstep_precision
```

When testing is enabled, CTest runs all seven examples. Every program is
standalone and returns a nonzero exit status if its checks fail. The examples
do not become build targets in projects consuming the qstep interface target.
