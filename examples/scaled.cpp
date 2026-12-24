#include <cstdint>
#include <cstdio>
#include <qstep/qstep.hpp>

int main() {
  // A device protocol uses 12 unsigned bits, stored in uint16_t.
  // Code 0 represents -1.0; each step is 0.125 real units.
  constexpr qstep::code_range<std::uint16_t> codes{.min = 0, .max = 4095};
  constexpr auto rule = qstep::make_scaled<std::uint16_t>(0.125f, -1.0f, codes);
  static_assert(rule.has_value());
  static_assert(rule->code_min() == 0 && rule->code_max() == 4095);
  static_assert(rule->value_min() == -1.0f && rule->value_max() == 510.875f);
  static_assert(rule->resolution() == 0.125f);

  const auto encoded = rule->quantize(1.5f);
  if (!encoded || *encoded != 20) return 1;
  const auto decoded = rule->dequantize(*encoded);
  if (!decoded || *decoded != 1.5f) return 1;

  // Without codes, the same grid uses the full uint16_t interval.
  constexpr auto full = qstep::make_scaled<std::uint16_t>(0.125f, -1.0f);
  static_assert(full.has_value());
  static_assert(full->code_max() == 65535);

  // A value can fit the full representation but not the protocol interval.
  const auto outside = rule->dequantize(4096);
  if (outside || outside.error() != qstep::error::invalid_code) return 1;

  std::printf("Scaled: 1.5 -> %u -> %.3f; code interval [%u, %u]\n",
              static_cast<unsigned>(*encoded), static_cast<double>(*decoded),
              static_cast<unsigned>(rule->code_min()),
              static_cast<unsigned>(rule->code_max()));
  return 0;
}
