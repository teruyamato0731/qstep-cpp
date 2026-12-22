#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <limits>
#include <qstep/qstep.hpp>
#include <random>

namespace {
using qstep::error;
using qstep::make_scaled;

template <class Scale, class Offset>
concept DeducesScaled =
    requires(Scale s, Offset b) { make_scaled<std::int16_t>(s, b); };

template <class Real, class Scale, class Offset>
concept AcceptsScaled =
    requires(Scale s, Offset b) { make_scaled<std::int16_t, Real>(s, b); };

static_assert(DeducesScaled<float, float> && DeducesScaled<double, double>);
static_assert(!DeducesScaled<float, double> && !DeducesScaled<float, int>);
static_assert(!DeducesScaled<long double, long double>);
static_assert(AcceptsScaled<double, float, double>);
static_assert(!AcceptsScaled<float, double, float>);
static_assert(
    std::same_as<decltype(make_scaled<std::int8_t>(0.5)),
                 std::expected<qstep::quantizer<std::int8_t, double,
                                                qstep::method::scaled>,
                               error>>);

constexpr auto grid = make_scaled<std::int8_t>(0.5f, 2.f, {-4, 4});
static_assert(grid.has_value());
static_assert(grid->value_min() == 0.f && grid->value_max() == 4.f);
static_assert(grid->resolution() == 0.5f);
static_assert(grid->quantize(1.75f).value() == -1);
static_assert(grid->quantize(2.25f).value() == 1);
static_assert(grid->dequantize(-2).value() == 1.f);
static_assert(grid->dequantize(256U).error() == error::invalid_code);
static_assert(grid->quantize(-0.01f).error() == error::out_of_range);
static_assert(grid->quantize_saturated(-0.01f).value() == -4);
static_assert(make_scaled<std::int8_t>(0.f).error() ==
              error::invalid_parameters);
static_assert(make_scaled<std::int8_t>(0.f, 0.f, {1, 1}).error() ==
              error::invalid_code_range);
static_assert(make_scaled<std::uint32_t>(0.5f).error() ==
              error::unsupported_grid);
static_assert(make_scaled<std::uint32_t>(0.5).has_value());
static_assert(make_scaled<std::int32_t>(1.f, 0.f, {-8388608, 2}).error() ==
              error::unsupported_grid);

TEST(Scaled, ValidationAndBoundaries) {
  const auto inf = std::numeric_limits<float>::infinity();
  const auto nan = std::numeric_limits<float>::quiet_NaN();
  const auto sub = std::numeric_limits<float>::denorm_min();
  const auto max = std::numeric_limits<float>::max();
  EXPECT_EQ(make_scaled<std::int8_t>(inf).error(), error::invalid_parameters);
  EXPECT_EQ(make_scaled<std::int8_t>(1.f, nan).error(),
            error::invalid_parameters);
  EXPECT_EQ(make_scaled<std::int8_t>(-1.f).error(), error::invalid_parameters);
  EXPECT_EQ(make_scaled<std::int8_t>(sub).error(), error::unsupported_grid);
  ASSERT_TRUE(make_scaled<std::int8_t>(4.f * sub));
  EXPECT_EQ(make_scaled<std::int8_t>(max).error(), error::unsupported_grid);
  EXPECT_EQ(make_scaled<std::int8_t>(1.f, max).error(),
            error::unsupported_grid);
  EXPECT_EQ(make_scaled<std::int8_t>(0.001f, 1e6f).error(),
            error::unsupported_grid);
  EXPECT_EQ(grid->quantize_saturated(inf).error(), error::non_finite);
  EXPECT_EQ(grid->quantize_saturated(-inf).error(), error::non_finite);
  EXPECT_EQ(grid->quantize_saturated(nan).error(), error::non_finite);
  EXPECT_EQ(grid->quantize(std::nextafter(4.f, inf)).error(),
            error::out_of_range);
  EXPECT_EQ(grid->quantize_saturated(std::nextafter(4.f, inf)).value(), 4);
  EXPECT_EQ(grid->quantize(grid->value_min()).value(), -4);
  EXPECT_EQ(grid->quantize(grid->value_max()).value(), 4);
}

TEST(Scaled, FmaContractionDoesNotChangeGrid) {
  constexpr auto baked = make_scaled<std::uint8_t>(0.001f, -0.25f);
  static_assert(std::bit_cast<std::uint32_t>(baked->value_max()) ==
                0x3ba3d740U);
  volatile float scale = 0.001f;
  volatile float offset = -0.25f;
  const auto live = make_scaled<std::uint8_t>(static_cast<float>(scale),
                                              static_cast<float>(offset));
  ASSERT_TRUE(live);
  EXPECT_EQ(std::bit_cast<std::uint32_t>(live->value_max()), 0x3ba3d740U);
  EXPECT_EQ(live->quantize(baked->value_max()).value(), 255);
  for (int code = 0; code <= 255; ++code) {
    EXPECT_EQ(std::bit_cast<std::uint32_t>(live->dequantize(code).value()),
              std::bit_cast<std::uint32_t>(baked->dequantize(code).value()));
  }
}

template <class Rep, class Real>
void Exhaustive(Real scale, Real offset) {
  const auto q = make_scaled<Rep>(scale, offset);
  ASSERT_TRUE(q);
  Real last = -std::numeric_limits<Real>::infinity();
  for (int code = q->code_min(); code <= q->code_max(); ++code) {
    SCOPED_TRACE(code);
    const auto x = q->dequantize(code);
    ASSERT_TRUE(x);
    ASSERT_GT(*x, last);
    ASSERT_EQ(q->quantize(*x).value(), code);
    last = *x;
  }
  // Use an independent wider-precision reference for representative inputs.
  std::mt19937 engine(772);
  const long double step = scale;
  for (int i = 0; i < 4096; ++i) {
    const int code = static_cast<int>(engine() % 20) + 1;
    const auto x = static_cast<Real>(
        (static_cast<long double>(code) + (engine() % 32) / 32.L) * step +
        static_cast<long double>(offset));
    const auto k = q->quantize(x);
    ASSERT_TRUE(k);
    ASSERT_EQ(k, q->quantize_saturated(x));
    const auto ideal =
        std::round((static_cast<long double>(x) - offset) / step);
    ASSERT_LE(std::abs(static_cast<long double>(*k) - ideal), 1.L);
    const auto recovered = q->dequantize(*k);
    ASSERT_TRUE(recovered);
    ASSERT_LE(std::abs(static_cast<long double>(*recovered) - x), step);
  }
}

TEST(Scaled, IndependentReferencesAndRoundTrips) {
  Exhaustive<std::int8_t>(0.125f, -1.f);
  Exhaustive<std::uint16_t>(0.001f, -0.25f);
  Exhaustive<std::int16_t>(0.002, 0.25);
  const auto large = make_scaled<std::uint32_t>(0.001, -0.25);
  ASSERT_TRUE(large);
  for (std::uint64_t k :
       {0ULL, 1ULL, 1234567ULL, 4294967294ULL, 4294967295ULL}) {
    ASSERT_EQ(large->quantize(large->dequantize(k).value()).value(), k);
  }
  EXPECT_EQ(large->dequantize(4294967296ULL).error(), error::invalid_code);
}
}  // namespace
