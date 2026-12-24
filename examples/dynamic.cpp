#include <cmath>
#include <cstdint>
#include <cstdio>
#include <qstep/qstep.hpp>

int main() {
  constexpr qstep::code_range<std::uint16_t> codes{0, 4095};
  const auto binary = qstep::make_q<std::uint16_t>(8, codes);
  const auto scaled = qstep::make_scaled<std::uint16_t>(0.125f, -1.0f, codes);
  const auto range = qstep::make_range<std::uint16_t>(0.0f, 3.0f, codes);
  if (!binary || !scaled || !range) return 1;

  // The quantizer owns a valid rule; there is no invalid default state.
  qstep::quantizer<std::uint16_t> rule = *binary;
  const auto check = [&](std::uint16_t expected) {
    const auto encoded = rule.quantize(1.5f);
    if (!encoded || *encoded != expected) return false;
    const auto decoded = rule.dequantize(*encoded);
    if (!decoded || std::abs(*decoded - 1.5f) > rule.resolution()) return false;
    std::printf("Code %u -> %.6f (resolution %.6f)\n",
                static_cast<unsigned>(*encoded), static_cast<double>(*decoded),
                static_cast<double>(rule.resolution()));
    return true;
  };

  // For example, a runtime device selection can change the active grid.
  if (!check(384)) return 1;
  rule = *scaled;
  if (!check(20)) return 1;
  rule = *range;
  if (!check(2048)) return 1;
  return 0;
}
