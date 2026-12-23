#include <cmath>
#include <cstdint>
#include <cstdio>
#include <qstep/qstep.hpp>

int main() {
  // A signed, hundredths-of-a-degree Celsius wire value.
  // Both endpoints use the same grid; framing and byte order are external.
  constexpr auto temperature =
      qstep::make_scaled<std::int16_t>(0.01f, 0.0f, {-4000, 12500});
  static_assert(temperature.has_value());

  const float measured_celsius = -12.34f;  // Simulated sensor reading.
  const auto encoded = temperature->quantize(measured_celsius);
  if (!encoded) return 1;

  // This integer is what a protocol can carry; no native object bytes or
  // floating-point values need to be transmitted.
  const std::int16_t received = *encoded;
  const auto decoded = temperature->dequantize(received);
  if (!decoded || *encoded != -1234) return 1;
  if (std::abs(*decoded - measured_celsius) > temperature->resolution())
    return 1;

  // A strict sensor policy reports an out-of-range reading instead of
  // silently clamping it. The receiving side also validates its code.
  const auto bad_reading = temperature->quantize(130.0f);
  const auto bad_code = temperature->dequantize(13000);
  if (bad_reading || bad_reading.error() != qstep::error::out_of_range ||
      bad_code || bad_code.error() != qstep::error::invalid_code)
    return 1;

  std::printf("Temperature %.2f C -> %d -> %.2f C\n",
              static_cast<double>(measured_celsius), static_cast<int>(*encoded),
              static_cast<double>(*decoded));
  return 0;
}
