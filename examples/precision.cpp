#include <cstdint>
#include <cstdio>
#include <limits>
#include <qstep/qstep.hpp>

int main() {
  // float cannot represent every integer code of a full uint32_t grid.
  constexpr auto narrow = qstep::make_q<std::uint32_t>(8);
  static_assert(!narrow && narrow.error() == qstep::error::unsupported_grid);

  // double can represent all 32-bit integer codes with binary scaling.
  constexpr auto wide = qstep::make_q<std::uint32_t, double>(8);
  static_assert(wide.has_value());
  constexpr auto max = std::numeric_limits<std::uint32_t>::max();
  constexpr auto decoded = wide->dequantize(max);
  static_assert(decoded.has_value());
  static_assert(*decoded == 16777215.99609375);
  static_assert(wide->quantize(*decoded) == max);
  static_assert(wide->quantize(1.5f) == 384u);

  // Explicit double also permits mixed float/double factory arguments.
  constexpr auto mixed = qstep::make_scaled<std::int16_t, double>(0.125f, -1.0);
  static_assert(mixed.has_value());
  static_assert(mixed->quantize(1.5) == 20);
  static_assert(mixed->dequantize(20) == 1.5);

  std::printf("uint32_t maximum Q8 code -> %.8f\n", *decoded);
  return 0;
}
