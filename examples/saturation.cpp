#include <cstdint>
#include <cstdio>
#include <limits>
#include <qstep/qstep.hpp>

int main() {
  // A controller command accepts -10 to 10, in units of 0.5 per code.
  constexpr auto rule = qstep::make_scaled<std::int8_t>(0.5f, 0.0f, {-20, 20});
  static_assert(rule.has_value());

  const auto rejected = rule->quantize(11.0f);
  if (rejected || rejected.error() != qstep::error::out_of_range) return 1;

  const auto upper = rule->quantize_saturated(11.0f);
  const auto lower = rule->quantize_saturated(-11.0f);
  if (!upper || *upper != 20 || !lower || *lower != -20) return 1;

  // Saturation is not a substitute for checking sensor validity.
  const auto nan =
      rule->quantize_saturated(std::numeric_limits<float>::quiet_NaN());
  const auto infinity =
      rule->quantize_saturated(std::numeric_limits<float>::infinity());
  if (nan || nan.error() != qstep::error::non_finite || infinity ||
      infinity.error() != qstep::error::non_finite)
    return 1;

  const auto outside = rule->dequantize(-21);
  const auto wide = rule->dequantize(256);  // Must not narrow to zero.
  if (outside || outside.error() != qstep::error::invalid_code || wide ||
      wide.error() != qstep::error::invalid_code)
    return 1;

  constexpr auto invalid_range =
      qstep::make_scaled<std::int8_t>(0.5f, 0.0f, {20, 20});
  constexpr auto invalid_scale = qstep::make_scaled<std::int8_t>(0.0f);
  static_assert(!invalid_range &&
                invalid_range.error() == qstep::error::invalid_code_range);
  static_assert(!invalid_scale &&
                invalid_scale.error() == qstep::error::invalid_parameters);

  std::printf("Strict: rejected; saturated: %d, %d\n", static_cast<int>(*lower),
              static_cast<int>(*upper));
  return 0;
}
