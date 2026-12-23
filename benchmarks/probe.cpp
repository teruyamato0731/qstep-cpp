#include "probe.hpp"

namespace qstep_bench {

std::expected<Rep, qstep::error> encode(const Rule& rule, Real value) noexcept {
  return rule.quantize(value);
}

std::expected<Rep, qstep::error> encode_saturated(const Rule& rule,
                                                  Real value) noexcept {
  return rule.quantize_saturated(value);
}

std::expected<Real, qstep::error> decode(const Rule& rule, int code) noexcept {
  return rule.dequantize(code);
}

}  // namespace qstep_bench
