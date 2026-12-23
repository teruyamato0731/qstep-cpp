#pragma once

#include <cstdint>
#include <expected>

#include "qstep/qstep.hpp"

namespace qstep_bench {

using Rep = std::int16_t;
using Real = float;
using Rule = qstep::quantizer<Rep, Real, QSTEP_PROBE_METHOD>;

std::expected<Rep, qstep::error> encode(const Rule& rule, Real value) noexcept;
std::expected<Rep, qstep::error> encode_saturated(const Rule& rule,
                                                  Real value) noexcept;
std::expected<Real, qstep::error> decode(const Rule& rule, int code) noexcept;

}  // namespace qstep_bench
