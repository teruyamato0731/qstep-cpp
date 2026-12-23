#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <expected>
#include <limits>
#include <qstep/qstep.hpp>
#include <type_traits>

namespace {
template <class Rep, class Real, class Rule>
void check_grid(const Rule& specific, long double step, long double offset,
                bool exact) {
  const qstep::quantizer<Rep, Real> dynamic = specific;
  const auto lo = static_cast<std::int64_t>(specific.code_min());
  const auto hi = static_cast<std::int64_t>(specific.code_max());
  const long double low = specific.value_min();
  const long double high = specific.value_max();

  // Fixed, evenly spaced points including both code and value endpoints.
  // Avoid std::uniform_real_distribution's implementation-dependent mapping.
  constexpr int subdivisions = 1024;
  for (int i = 0; i <= subdivisions; ++i) {
    const auto code = lo + (hi - lo) * i / subdivisions;
    const auto decoded = specific.dequantize(code);
    ASSERT_TRUE(decoded);
    EXPECT_EQ(decoded, dynamic.dequantize(code));
    const long double ideal = offset + step * code;
    EXPECT_LE(std::abs(static_cast<long double>(*decoded) - ideal),
              exact ? 0.0L : step);
    const auto recoded = specific.quantize(*decoded);
    ASSERT_TRUE(recoded);
    EXPECT_EQ(recoded, dynamic.quantize(*decoded));
    EXPECT_LE(std::abs(static_cast<std::int64_t>(*recoded) - code),
              exact ? 0 : 1);

    const auto x = static_cast<Real>(low + (high - low) * i / subdivisions);
    const auto encoded = specific.quantize(x);
    ASSERT_TRUE(encoded);
    EXPECT_EQ(encoded, specific.quantize_saturated(x));
    EXPECT_EQ(encoded, dynamic.quantize(x));
    EXPECT_EQ(encoded, dynamic.quantize_saturated(x));
    const long double reference =
        std::round((static_cast<long double>(x) - offset) / step);
    EXPECT_LE(std::abs(static_cast<long double>(*encoded) - reference),
              exact ? 0.0L : 1.0L);
  }

  const auto lower = std::nextafter(specific.value_min(),
                                    -std::numeric_limits<Real>::infinity());
  const auto upper = std::nextafter(specific.value_max(),
                                    std::numeric_limits<Real>::infinity());
  EXPECT_EQ(dynamic.quantize(lower),
            std::unexpected(qstep::error::out_of_range));
  EXPECT_EQ(dynamic.quantize(upper),
            std::unexpected(qstep::error::out_of_range));
  EXPECT_EQ(dynamic.quantize_saturated(lower), specific.code_min());
  EXPECT_EQ(dynamic.quantize_saturated(upper), specific.code_max());
  EXPECT_EQ(dynamic.quantize(std::numeric_limits<Real>::quiet_NaN()),
            std::unexpected(qstep::error::non_finite));
  EXPECT_EQ(dynamic.quantize_saturated(std::numeric_limits<Real>::infinity()),
            std::unexpected(qstep::error::non_finite));
  EXPECT_EQ(dynamic.dequantize(std::numeric_limits<std::uint64_t>::max()),
            std::unexpected(qstep::error::invalid_code));
}

template <class Rep, class Real>
void check_types() {
  constexpr Rep lo = std::is_signed_v<Rep> ? Rep(-64) : Rep(0);
  constexpr Rep hi = std::is_signed_v<Rep> ? Rep(63) : Rep(127);
  constexpr qstep::code_range<Rep> small{lo, hi};
  const auto q = qstep::make_q<Rep, Real>(7, small);
  ASSERT_TRUE(q);
  check_grid<Rep, Real>(*q, 1.0L / 128, 0, true);

  const auto scaled =
      qstep::make_scaled<Rep, Real>(Real(0.1), Real(-0.25), small);
  ASSERT_TRUE(scaled);
  check_grid<Rep, Real>(*scaled, Real(0.1), Real(-0.25), false);

  // Exercise a high-valued subset even if float cannot represent every
  // full-range 32-bit code. The theoretical grid is relative to the range.
  constexpr auto top = std::numeric_limits<Rep>::max();
  constexpr auto bottom =
      static_cast<Rep>(static_cast<std::int64_t>(top) - 127);
  const auto range =
      qstep::make_range<Rep, Real>(Real(-1), Real(3.3), {bottom, top});
  ASSERT_TRUE(range);
  const long double step = (static_cast<long double>(Real(3.3)) + 1.0L) / 127;
  check_grid<Rep, Real>(*range, step, -1.0L - step * bottom, false);
}

TEST(CrossTypeNumerics, AllSupportedRepsAndRealTypes) {
  check_types<std::int8_t, float>();
  check_types<std::uint8_t, float>();
  check_types<std::int16_t, float>();
  check_types<std::uint16_t, float>();
  check_types<std::int32_t, float>();
  check_types<std::uint32_t, float>();
  check_types<std::int8_t, double>();
  check_types<std::uint8_t, double>();
  check_types<std::int16_t, double>();
  check_types<std::uint16_t, double>();
  check_types<std::int32_t, double>();
  check_types<std::uint32_t, double>();
}
}  // namespace
