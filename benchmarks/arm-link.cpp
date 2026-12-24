#include "probe.hpp"

namespace {

using namespace qstep_bench;
constexpr qstep::code_range<Rep> codes{-2048, 2047};

template <qstep::method Method>
auto make_rule(unsigned selection) noexcept {
  constexpr auto q = qstep::make_q<Rep>(8, codes);
  constexpr auto scaled = qstep::make_scaled<Rep>(1.0f / 256, 0.0f, codes);
  constexpr auto range = qstep::make_range<Rep>(-8.0f, 2047.0f / 256, codes);
  static_assert(q && scaled && range);
  if constexpr (Method == qstep::method::q_format) {
    return *q;
  } else if constexpr (Method == qstep::method::scaled) {
    return *scaled;
  } else if constexpr (Method == qstep::method::range) {
    return *range;
  } else {
    using Dynamic = qstep::quantizer<Rep, Real>;
    if (selection == 1) return Dynamic{*scaled};
    if (selection == 2) return Dynamic{*range};
    return Dynamic{*q};
  }
}

}  // namespace

// Link-only entry symbol, not an MCU reset handler or bootable firmware.
extern "C" int qstep_probe_entry(int code, unsigned selection) noexcept {
  using namespace qstep_bench;
  const auto rule = make_rule<QSTEP_PROBE_METHOD>(selection);
  if (code < codes.min || code > codes.max) return 1;
  const auto value = static_cast<Real>(code) / 256.0f;
  const auto encoded = encode(rule, value);
  const auto decoded = decode(rule, code);
  const auto saturated = encode_saturated(rule, value + 32.0f);
  if (!encoded || *encoded != code || !decoded || *decoded != value ||
      !saturated || *saturated != codes.max)
    return 1;
  return 0;
}
