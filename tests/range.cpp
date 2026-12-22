#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <qstep/qstep.hpp>

namespace {
using qstep::error;
using qstep::make_range;

template <class L, class H>
concept DeducesRange = requires(L l, H h) { make_range<std::uint8_t>(l, h); };

static_assert(DeducesRange<float, float>);
static_assert(!DeducesRange<float, double>);
static_assert(!DeducesRange<float, int>);
static_assert(make_range<std::uint8_t, double>(0.0f, 1.0).has_value());

constexpr auto midpoint = make_range<std::int8_t>(0.0f, 8.0f, {-3, 5});
static_assert(midpoint->quantize(0.5f).value() == -3);
static_assert(midpoint->quantize(2.5f).value() == -1);
static_assert(midpoint->quantize(3.5f).value() == 1);
static_assert(midpoint->quantize(8.0f).value() == 5);
static_assert(midpoint->dequantize(-3).value() == 0.0f);
static_assert(midpoint->dequantize(5).value() == 8.0f);
static_assert(make_range<std::uint8_t>(-std::numeric_limits<float>::max(), 1.0f)
                  .error() == error::unsupported_grid);

TEST(RangeQuantizer, ChecksInputsBeforeReturnOrNarrowing) {
  const float nan = std::numeric_limits<float>::quiet_NaN();
  const float inf = std::numeric_limits<float>::infinity();
  EXPECT_EQ(make_range<std::uint8_t>(nan, 1.0f, {3, 3}).error(),
            error::invalid_code_range);
  EXPECT_EQ(make_range<std::uint8_t>(0.0f, inf).error(),
            error::invalid_parameters);
  EXPECT_EQ(make_range<std::uint8_t>(1.0f, 1.0f).error(),
            error::invalid_parameters);
  const auto grid = make_range<std::uint8_t>(0.0f, 1.0f, {2, 10});
  ASSERT_TRUE(grid);
  EXPECT_EQ(grid->quantize(-1.0f).error(), error::out_of_range);
  EXPECT_EQ(grid->quantize_saturated(-1.0f).value(), 2);
  EXPECT_EQ(grid->quantize_saturated(2.0f).value(), 10);
  EXPECT_EQ(grid->quantize_saturated(inf).error(), error::non_finite);
  EXPECT_EQ(grid->quantize_saturated(nan).error(), error::non_finite);
  EXPECT_EQ(grid->dequantize(256).error(), error::invalid_code);
  EXPECT_EQ(grid->dequantize(-1).error(), error::invalid_code);
  EXPECT_EQ(grid->dequantize(11).error(), error::invalid_code);
}

TEST(RangeQuantizer, PreservesExplicitEndpointsAndSignedZero) {
  const auto lower_zero = make_range<std::uint8_t>(-0.0f, 2.0f);
  const auto upper_zero = make_range<std::uint8_t>(-2.0f, -0.0f);
  ASSERT_TRUE(lower_zero);
  ASSERT_TRUE(upper_zero);
  EXPECT_TRUE(std::signbit(lower_zero->dequantize(0).value()));
  EXPECT_TRUE(std::signbit(upper_zero->dequantize(255).value()));
  EXPECT_EQ(lower_zero->quantize(0.0f).value(), 0);
  EXPECT_EQ(upper_zero->quantize(0.0f).value(), 255);
}

TEST(RangeQuantizer, UsesRelativeCoordinatesForHighCodeRanges) {
  constexpr auto hi = std::numeric_limits<std::uint32_t>::max();
  constexpr auto grid = make_range<std::uint32_t>(0.0f, 4.0f, {hi - 4, hi});
  static_assert(grid->quantize(1.5f).value() == hi - 2);
  static_assert(grid->dequantize(hi - 1).value() == 3.0f);
  EXPECT_EQ(make_range<std::uint32_t>(0.0f, 1.0f).error(),
            error::unsupported_grid);
  const auto full = make_range<std::uint32_t>(0.0, 1.0);
  ASSERT_TRUE(full);
  EXPECT_EQ(full->quantize(0.5).value(), std::uint32_t{1} << 31);
  EXPECT_EQ(full->dequantize(hi).value(), 1.0);
}

TEST(RangeQuantizer, SeparateProductMatchesConstantEvaluation) {
  constexpr auto baked = make_range<std::uint8_t>(-0.25f, 0.005f);
  static_assert(std::bit_cast<std::uint32_t>(baked->dequantize(230).value()) ==
                0xbca3d708U);
  volatile float low = -0.25f;
  volatile float high = 0.005f;
  const auto live = make_range<std::uint8_t>(static_cast<float>(low),
                                             static_cast<float>(high));
  ASSERT_TRUE(live);
  for (int i = 0; i <= 255; ++i) {
    EXPECT_EQ(std::bit_cast<std::uint32_t>(live->dequantize(i).value()),
              std::bit_cast<std::uint32_t>(baked->dequantize(i).value()));
  }
}

TEST(RangeQuantizer, AdcGridMatchesIndependentReferenceAndRoundTrips) {
  constexpr float upper = 3.3f;
  constexpr int top = 4095;
  const auto grid = make_range<std::uint16_t>(0.0f, upper, {0, top});
  ASSERT_TRUE(grid);
  float prev = -1.0f;
  for (int i = 0; i <= top; ++i) {
    const float value = grid->dequantize(i).value();
    EXPECT_GT(value, prev);
    EXPECT_EQ(grid->quantize(value).value(), i);
    const long double reference = static_cast<long double>(i) * upper / top;
    EXPECT_LE(std::abs(value - reference), grid->resolution());
    prev = value;
  }
  for (int i = 0; i <= 20000; ++i) {
    const float input =
        static_cast<float>(static_cast<long double>(upper) * i / 20000.0L);
    const auto result = grid->quantize(input);
    ASSERT_TRUE(result);
    EXPECT_EQ(grid->quantize_saturated(input), result);
    const auto exact =
        std::round(static_cast<long double>(input) / upper * top);
    EXPECT_LE(std::abs(static_cast<long double>(*result) - exact), 1.0L);
  }
}
}  // namespace
