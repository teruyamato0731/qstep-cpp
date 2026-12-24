#include <cstdint>
#include <cstdio>
#include <qstep/qstep.hpp>

int main() {
  // Q-format with eight fractional bits: one code is 1/256 of a unit.
  constexpr auto q = qstep::make_q<std::int16_t>(8, {-2048, 2047});
  static_assert(q.has_value());
  static_assert(q->resolution() == 1.0f / 256.0f);
  static_assert(q->code_min() == -2048 && q->code_max() == 2047);
  static_assert(q->value_min() == -8.0f);
  static_assert(q->value_max() == 2047.0f / 256.0f);

  // The grid is usable at compile time, including midpoint rounding.
  static_assert(q->quantize(0.5f / 256.0f) == 1);
  static_assert(q->quantize(-0.5f / 256.0f) == -1);

  const auto encoded = q->quantize(-1.5f);
  if (!encoded || *encoded != -384) return 1;
  const auto decoded = q->dequantize(*encoded);
  if (!decoded || *decoded != -1.5f) return 1;

  std::printf("Q8: -1.5 -> %d -> %.3f\n", static_cast<int>(*encoded),
              static_cast<double>(*decoded));
  return 0;
}
