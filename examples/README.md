# Embedded quantization examples

These host-run examples use the same checked, allocation-free scalar API that
can be used in a microcontroller. They simulate the input values, not a real ADC
peripheral, sensor, transport or packet framing implementation.

| Example | Method | Demonstration |
| --- | --- | --- |
| [`adc.cpp`](adc.cpp) | `make_range` | Convert a 12-bit ADC code to voltage using explicit real/code endpoints; reject an invalid wide register value before narrowing. |
| [`sensor.cpp`](sensor.cpp) | `make_scaled` | Encode a signed temperature to a compact hundredths-of-a-degree integer, decode, and reject both invalid measurements and invalid received codes. |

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
./build/examples/examples/qstep_adc
./build/examples/examples/qstep_sensor
```

When testing is enabled, CTest builds and runs both examples. The examples
do not become build targets in projects consuming the qstep interface target.
