#include <cstdint>
#include <cstdio>
#include <qstep/qstep.hpp>

int main() {
  // Example 12-bit ADC with an ideal 3.3 V full-scale input.
  // Read the peripheral's wider register before narrowing it to a code.
  constexpr auto adc = qstep::make_range<std::uint16_t>(0.0f, 3.3f, {0, 4095});
  static_assert(adc.has_value());

  constexpr std::uint32_t raw = 2048;
  const auto voltage = adc->dequantize(raw);
  if (!voltage) return 1;

  // An out-of-range register value must not wrap around to a valid code.
  const auto invalid = adc->dequantize(std::uint32_t{65536});
  if (invalid || invalid.error() != qstep::error::invalid_code) return 1;

  // Useful when creating ideal test patterns for a host or simulator.
  const auto round_trip = adc->quantize(*voltage);
  if (!round_trip || *round_trip != raw) return 1;
  std::printf("ADC %u -> %.6f V (resolution %.6f V/code)\n",
              static_cast<unsigned>(raw), static_cast<double>(*voltage),
              static_cast<double>(adc->resolution()));
  return 0;
}
