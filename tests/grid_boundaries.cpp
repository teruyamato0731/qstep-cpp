#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <qstep/qstep.hpp>
#include <random>
#include <tuple>

namespace {

template <class Pair>
class GridBoundaryTest : public ::testing::Test {
 protected:
  using Rep = std::tuple_element_t<0, Pair>;
  using Real = std::tuple_element_t<1, Pair>;

  template <class Grid>
  static void Check(const Grid& grid) {
    const auto lo = static_cast<std::int64_t>(grid.code_min());
    const auto hi = static_cast<std::int64_t>(grid.code_max());
    const Real a = grid.value_min();
    const Real b = grid.value_max();
    ASSERT_TRUE(std::isfinite(a) && std::isfinite(b) && a < b);
    ASSERT_EQ(grid.dequantize(lo), a);
    ASSERT_EQ(grid.dequantize(hi), b);
    ASSERT_EQ(grid.quantize(a), grid.code_min());
    ASSERT_EQ(grid.quantize(b), grid.code_max());

    Real previous_value = a;
    auto previous_code = lo;
    for (int k = 0; k <= 32; ++k) {
      // Compute the sample code in a signed wide type, including uint32_t.
      const auto code = lo + (hi - lo) * k / 32;
      const auto decoded = grid.dequantize(code);
      ASSERT_TRUE(decoded);
      ASSERT_TRUE(std::isfinite(*decoded));
      EXPECT_GE(*decoded, previous_value);
      EXPECT_GE(*decoded, a);
      EXPECT_LE(*decoded, b);
      // A valid decoded value must be encodable; exact code round trips
      // are intentionally not required for arbitrary scaled/range grids.
      EXPECT_TRUE(grid.quantize(*decoded));
      previous_value = *decoded;

      const Real input = std::lerp(a, b, static_cast<Real>(k) / Real{32});
      const auto encoded = grid.quantize(input);
      ASSERT_TRUE(encoded);
      EXPECT_GE(static_cast<std::int64_t>(*encoded), previous_code);
      EXPECT_EQ(grid.quantize_saturated(input), encoded);
      previous_code = *encoded;
    }

    const Real below =
        std::nextafter(a, -std::numeric_limits<Real>::infinity());
    const Real above = std::nextafter(b, std::numeric_limits<Real>::infinity());
    if (std::isfinite(below)) {
      EXPECT_EQ(grid.quantize(below),
                std::unexpected(qstep::error::out_of_range));
      EXPECT_EQ(grid.quantize_saturated(below), grid.code_min());
    }
    if (std::isfinite(above)) {
      EXPECT_EQ(grid.quantize(above),
                std::unexpected(qstep::error::out_of_range));
      EXPECT_EQ(grid.quantize_saturated(above), grid.code_max());
    }
    EXPECT_EQ(grid.dequantize(lo - 1),
              std::unexpected(qstep::error::invalid_code));
    EXPECT_EQ(grid.dequantize(hi + 1),
              std::unexpected(qstep::error::invalid_code));
  }
};

using GridTypes = ::testing::Types<
    std::tuple<std::int8_t, float>, std::tuple<std::uint8_t, float>,
    std::tuple<std::int16_t, float>, std::tuple<std::uint16_t, float>,
    std::tuple<std::int32_t, float>, std::tuple<std::uint32_t, float>,
    std::tuple<std::int8_t, double>, std::tuple<std::uint8_t, double>,
    std::tuple<std::int16_t, double>, std::tuple<std::uint16_t, double>,
    std::tuple<std::int32_t, double>, std::tuple<std::uint32_t, double>>;
TYPED_TEST_SUITE(GridBoundaryTest, GridTypes);

TYPED_TEST(GridBoundaryTest, RandomAcceptedGridsPreserveConversionContract) {
  using Rep = typename TestFixture::Rep;
  using Real = typename TestFixture::Real;
  using L = std::numeric_limits<Real>;
  using C = std::numeric_limits<Rep>;
  std::mt19937_64 rng(20261223);
  std::uniform_int_distribution<int> exponent(L::min_exponent - L::digits + 1,
                                              L::max_exponent - 2);
  std::uniform_int_distribution<std::int64_t> code(
      static_cast<std::int64_t>(C::lowest()),
      static_cast<std::int64_t>(C::max()));
  std::uniform_real_distribution<Real> fraction(Real{0.5}, Real{1});
  int accepted = 0;
  int rejected = 0;
  for (int i = 0; i < 1000; ++i) {
    SCOPED_TRACE(i);
    auto lo = code(rng);
    auto hi = code(rng);
    if (i % 2 == 0) {
      hi = std::min(static_cast<std::int64_t>(C::max()),
                    lo + static_cast<std::int64_t>(1 + rng() % 1024));
    }
    if (lo == hi) continue;
    if (lo > hi) std::swap(lo, hi);
    const qstep::code_range<Rep> codes{static_cast<Rep>(lo),
                                       static_cast<Rep>(hi)};
    const Real step = std::ldexp(fraction(rng), exponent(rng));
    Real bias = std::ldexp(fraction(rng), exponent(rng));
    if (rng() % 2) bias = -bias;
    if (i % 3 == 0) bias = 0;
    const auto scaled = qstep::make_scaled<Rep>(step, bias, codes);
    const auto range = qstep::make_range<Rep>(
        bias, bias + step * static_cast<Real>(hi - lo), codes);
    const auto q =
        qstep::make_q<Rep, Real>(static_cast<int>(rng() % 64), codes);
    const auto verify = [&](const auto& grid) {
      if (grid) {
        ++accepted;
        this->Check(*grid);
      } else {
        ++rejected;
      }
    };
    verify(scaled);
    verify(range);
    verify(q);
  }
  EXPECT_GT(accepted, 100);
  EXPECT_GT(rejected, 100);
}

}  // namespace
