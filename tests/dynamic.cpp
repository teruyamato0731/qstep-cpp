#include <gtest/gtest.h>

#include <bit>
#include <cstdint>
#include <limits>
#include <qstep/qstep.hpp>
#include <type_traits>
#include <utility>

namespace {
using Dynamic = qstep::quantizer<std::int16_t>;
using Q = qstep::quantizer<std::int16_t, float, qstep::method::q_format>;
using Scaled = qstep::quantizer<std::int16_t, float, qstep::method::scaled>;
using Range = qstep::quantizer<std::int16_t, float, qstep::method::range>;

static_assert(!std::is_default_constructible_v<Dynamic>);
static_assert(std::is_nothrow_convertible_v<Q, Dynamic>);
static_assert(std::is_nothrow_convertible_v<Scaled, Dynamic>);
static_assert(std::is_nothrow_convertible_v<Range, Dynamic>);
static_assert(std::is_nothrow_assignable_v<Dynamic&, Q>);
static_assert(std::is_nothrow_assignable_v<Dynamic&, Scaled>);
static_assert(std::is_nothrow_assignable_v<Dynamic&, Range>);
static_assert(!std::is_constructible_v<Q, Dynamic>);
static_assert(!std::is_constructible_v<Scaled, Q>);
static_assert(!std::is_constructible_v<
              Dynamic, qstep::quantizer<std::uint16_t>>);
static_assert(!std::is_constructible_v<
              Dynamic, qstep::quantizer<std::int16_t, double,
                                        qstep::method::range>>);

template <class T, class X>
concept CanEncode = requires(T rule, X x) {
  rule.quantize(x);
  rule.quantize_saturated(x);
};

template <class T, class I>
concept CanDecode = requires(T rule, I code) { rule.dequantize(code); };

static_assert(CanEncode<Dynamic, float>);
static_assert(!CanEncode<Dynamic, double>);
static_assert(!CanEncode<Dynamic, int>);
static_assert(CanEncode<qstep::quantizer<std::int16_t, double>, float>);
static_assert(CanDecode<Dynamic, std::uint64_t>);
static_assert(!CanDecode<Dynamic, bool>);
static_assert(!CanDecode<Dynamic, char>);

constexpr bool constant_evaluation() {
  Dynamic rule = qstep::make_q<std::int16_t>(8).value();
  if (rule.quantize(1.5f).value() != 384) return false;
  rule = qstep::make_scaled<std::int16_t>(0.125f, -1.0f).value();
  if (rule.quantize(1.5f).value() != 20) return false;
  rule = qstep::make_range<std::int16_t>(0.0f, 8.0f, {-3, 5}).value();
  return rule.quantize(3.5f).value() == 1 &&
         rule.dequantize(5).value() == 8.0f &&
         rule.dequantize(std::numeric_limits<std::uint64_t>::max()).error() ==
             qstep::error::invalid_code;
}

static_assert(constant_evaluation());

template <class Rule>
void compare(const Rule& specific, const Dynamic& dynamic) {
  EXPECT_EQ(specific.code_min(), dynamic.code_min());
  EXPECT_EQ(specific.code_max(), dynamic.code_max());
  EXPECT_EQ(specific.resolution(), dynamic.resolution());
  EXPECT_EQ(specific.value_min(), dynamic.value_min());
  EXPECT_EQ(specific.value_max(), dynamic.value_max());
  for (int code = specific.code_min(); code <= specific.code_max(); ++code) {
    const auto expected = specific.dequantize(code);
    const auto actual = dynamic.dequantize(code);
    ASSERT_TRUE(expected);
    ASSERT_TRUE(actual);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(*expected),
              std::bit_cast<std::uint32_t>(*actual));
    EXPECT_EQ(specific.quantize(*expected), dynamic.quantize(*expected));
  }
  for (float value : {-10000.0f, -1.0f, 0.0f, 0.5f, 1.5f, 10000.0f,
                      std::numeric_limits<float>::infinity(),
                      std::numeric_limits<float>::quiet_NaN()}) {
    EXPECT_EQ(specific.quantize(value), dynamic.quantize(value));
    EXPECT_EQ(specific.quantize_saturated(value),
              dynamic.quantize_saturated(value));
  }
  EXPECT_EQ(dynamic.dequantize(std::numeric_limits<std::uint64_t>::max())
                .error(),
            qstep::error::invalid_code);
}

TEST(DynamicQuantizer, PreservesRulesAcrossConstructionAndAssignment) {
  const auto q = qstep::make_q<std::int16_t>(8, {-100, 100}).value();
  const auto scaled =
      qstep::make_scaled<std::int16_t>(0.125f, -1.0f, {-100, 100}).value();
  const auto range =
      qstep::make_range<std::int16_t>(-0.0f, 8.0f, {-3, 5}).value();
  Dynamic rule = q;
  compare(q, rule);
  rule = scaled;
  compare(scaled, rule);
  rule = range;
  compare(range, rule);
  Dynamic copy = rule;
  compare(range, copy);
  rule = q;
  compare(range, copy);
  rule = copy;
  compare(range, rule);
  Dynamic moved = std::move(rule);
  compare(range, moved);
}
}  // namespace
