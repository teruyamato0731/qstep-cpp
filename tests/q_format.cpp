#include <qstep/qstep.hpp>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <type_traits>
#include <utility>

using namespace qstep;

#define CHECK(condition) do { \
  if (!(condition)) { \
    std::fprintf(stderr, "CHECK failed at %s:%d: %s\n", __FILE__, __LINE__, #condition); \
    std::abort(); \
  } \
} while (false)

template<class T>
concept q_rep_supported = requires { typename quantizer<T, float, method::q_format>; };
static_assert(q_rep_supported<std::int8_t>);
static_assert(q_rep_supported<std::uint8_t>);
static_assert(q_rep_supported<std::int16_t>);
static_assert(q_rep_supported<std::uint16_t>);
static_assert(q_rep_supported<std::int32_t>);
static_assert(q_rep_supported<std::uint32_t>);
static_assert(!q_rep_supported<std::uint64_t>);
static_assert(!q_rep_supported<char>);
static_assert(!q_rep_supported<bool>);
static_assert(!q_rep_supported<long double>);

template<class T>
concept q_real_supported = requires { typename quantizer<std::int16_t, T, method::q_format>; };
static_assert(q_real_supported<float> && q_real_supported<double>);
static_assert(!q_real_supported<long double> && !q_real_supported<int>);

template<class T>
concept accepts_q_float = requires(T x) { std::declval<quantizer<std::int16_t, float, method::q_format>>().quantize(x); };
static_assert(accepts_q_float<float>);
static_assert(!accepts_q_float<double>);
static_assert(!accepts_q_float<int>);
static_assert(!accepts_q_float<long double>);
static_assert(requires(quantizer<std::int8_t, double, method::q_format> q) { q.quantize(0.5f); });

template<class T>
concept make_q_with = requires(T x) { make_q<std::int8_t>(x); };
static_assert(make_q_with<int> && make_q_with<std::uint64_t>);
static_assert(!make_q_with<bool> && !make_q_with<char> && !make_q_with<double>);

constexpr bool static_tests() {
  constexpr auto config = make_q<std::int16_t>(8);
  static_assert(config.has_value());
  constexpr auto q = *config;
  static_assert(!std::is_default_constructible_v<decltype(q)>);
  static_assert(q.resolution() == 0.00390625f);
  static_assert(q.code_min() == -32768 && q.code_max() == 32767);
  static_assert(q.value_min() == -128.0f && q.value_max() == 32767.0f / 256);
  static_assert(q.quantize(1.5f).value() == 384);
  static_assert(q.dequantize(384).value() == 1.5f);
  static_assert(q.quantize(1.0f / 512).value() == 1);
  static_assert(q.quantize(-1.0f / 512).value() == -1);
  static_assert(q.quantize(2.5f / 256).value() == 3);
  static_assert(q.quantize(-2.5f / 256).value() == -3);
  static_assert(q.quantize(-0.0f).value() == 0);
  static_assert(q.quantize_saturated(-1000.0f).value() == -32768);
  static_assert(q.quantize_saturated(1000.0f).value() == 32767);
  static_assert(q.quantize(-1000.0f).error() == error::out_of_range);
  static_assert(q.dequantize(32768).error() == error::invalid_code);
  static_assert(q.dequantize(std::uint64_t(-1)).error() == error::invalid_code);
  static_assert(q.dequantize(-32769LL).error() == error::invalid_code);
  static_assert(make_q<std::int16_t>(-1).error() == error::invalid_parameters);
  static_assert(make_q<std::int16_t>(128).error() == error::unsupported_grid);
  static_assert(make_q<std::int16_t>(std::numeric_limits<std::uint64_t>::max()).error() == error::unsupported_grid);
  static_assert(make_q<std::int16_t>(0, {4, 4}).error() == error::invalid_code_range);
  static_assert(make_q<std::int16_t>(-1, {4, 4}).error() == error::invalid_code_range);
  static_assert(make_q<std::int16_t>(0, {5, -5}).error() == error::invalid_code_range);
  static_assert(make_q<std::int16_t>(0).has_value());
  static_assert(make_q<std::int16_t>(7).has_value());
  static_assert(make_q<std::int16_t>(15).has_value());
  static_assert(make_q<std::int16_t>(16).has_value());
  static_assert(make_q<std::int16_t>(127).has_value());
  static_assert(make_q<std::int16_t, double>(1023).has_value());
  static_assert(make_q<std::int16_t, double>(1024).error() == error::unsupported_grid);
  static_assert(make_q<std::uint32_t>(0).error() == error::unsupported_grid);
  static_assert(make_q<std::uint32_t, double>(0).has_value());
  static_assert(make_q<std::uint32_t>(0, {0, 16777216}).has_value());
  static_assert(make_q<std::uint32_t>(0, {0, 16777217}).error() == error::unsupported_grid);
  constexpr auto sub = make_q<std::int8_t>(0, {-3, 4});
  static_assert(sub->quantize(-3.0f).value() == -3);
  static_assert(sub->quantize(4.0f).value() == 4);
  static_assert(sub->dequantize(5).error() == error::invalid_code);
  static_assert(sub->quantize_saturated(-4.0f).value() == -3);
  constexpr auto z = make_q<std::uint8_t>(2);
  static_assert(z->dequantize(-1).error() == error::invalid_code);
  static_assert(z->dequantize(256).error() == error::invalid_code);
  static_assert(z->dequantize(255u).value() == 63.75f);
  return true;
}
static_assert(static_tests());

// This reference uses integer arithmetic for the ideal Q grid and does not call
// the implementation's rounding kernel. Tested values are exactly representable.
constexpr std::int64_t reference_round_half_away(std::int64_t twice_code) {
  if (twice_code >= 0) return (twice_code + 1) / 2;
  return -((-twice_code + 1) / 2);
}

template<class Rep>
void all_codes(int f) {
  auto made = make_q<Rep>(f);
  CHECK(made);
  auto q = *made;
  using Wide = std::int64_t;
  for (Wide code = q.code_min(); code <= static_cast<Wide>(q.code_max()); ++code) {
    auto d = q.dequantize(code);
    CHECK(d && std::isfinite(*d));
    CHECK(q.quantize(*d).has_value());
    CHECK(q.quantize(*d).value() == code);
    CHECK(*d == static_cast<float>(code) * q.resolution());
  }
}



// Runtime independent reference: the input Real value is exact in long double
// on the tested IEEE x86_64 platforms. Use ldexp and a magnitude-based
// reference so this check is independent of the implementation's rounding.
template<class Rep, class Real>
void reference_samples(int f, std::uint64_t seed, code_range<Rep> codes = {}) {
  auto made = make_q<Rep, Real>(f, codes);
  CHECK(made);
  const auto q = *made;
  const Real low = std::ldexp(static_cast<Real>(codes.min), -f);
  const Real high = std::ldexp(static_cast<Real>(codes.max), -f);
  CHECK(q.code_min() == codes.min && q.code_max() == codes.max);
  CHECK(q.value_min() == low && q.value_max() == high);
  CHECK(q.resolution() == std::ldexp(Real{1}, -f));
  auto next = [&seed] {
    seed ^= seed << 13;
    seed ^= seed >> 7;
    seed ^= seed << 17;
    return seed;
  };
  for (int i = 0; i < 120000; ++i) {
    Real x;
    if constexpr (std::same_as<Real, float>) {
      x = std::bit_cast<float>(static_cast<std::uint32_t>(next()));
    } else {
      x = std::bit_cast<double>(next());
    }
    if (!std::isfinite(x)) {
      CHECK(q.quantize(x).error() == error::non_finite);
      CHECK(q.quantize_saturated(x).error() == error::non_finite);
      continue;
    }
    const auto actual = q.quantize(x);
    const auto sat = q.quantize_saturated(x);
    if (x < low || x > high) {
      CHECK(!actual && actual.error() == error::out_of_range);
      CHECK(sat && *sat == (x < low ? codes.min : codes.max));
    } else {
      CHECK(actual && sat && *actual == *sat);
      const long double ideal = std::ldexp(static_cast<long double>(x), f);
      const long double magnitude = std::fabs(ideal);
      const long double whole = std::floor(magnitude);
      const long double rounded = std::copysign(whole + (magnitude - whole >= 0.5L), ideal);
      const long double limited =
          rounded < static_cast<long double>(codes.min)
              ? static_cast<long double>(codes.min)
              : (rounded > static_cast<long double>(codes.max)
                     ? static_cast<long double>(codes.max) : rounded);
      CHECK(static_cast<std::int64_t>(*actual) == static_cast<std::int64_t>(limited));
    }
  }
  // Adjacent values around each endpoint must classify consistently.
  for (Real endpoint : {low, high}) {
    const Real below = std::nextafter(endpoint, -std::numeric_limits<Real>::infinity());
    const Real above = std::nextafter(endpoint, std::numeric_limits<Real>::infinity());
    for (Real x : {below, endpoint, above}) {
      const auto a = q.quantize(x);
      if (x < low || x > high) {
        CHECK(!a && a.error() == error::out_of_range);
      } else {
        CHECK(a.has_value());
      }
    }
  }
}

void sampled_32bit_roundtrip() {
  const auto u = make_q<std::uint32_t, double>(16);
  const auto s = make_q<std::int32_t, double>(0);
  CHECK(u && s);
  std::uint64_t seed = 0x502202ULL;
  auto next = [&seed] {
    seed ^= seed << 13;
    seed ^= seed >> 7;
    seed ^= seed << 17;
    return seed;
  };
  for (int i = 0; i < 100000; ++i) {
    const auto unsigned_code = static_cast<std::uint32_t>(next());
    const auto signed_code = static_cast<std::int32_t>(static_cast<std::uint32_t>(next()));
    const auto du = u->dequantize(unsigned_code);
    const auto ds = s->dequantize(signed_code);
    CHECK(du && ds);
    CHECK(u->quantize(*du).value() == unsigned_code);
    CHECK(s->quantize(*ds).value() == signed_code);
  }
}

template<class Real>
void extreme_grid_midpoints() {
  const int f = std::numeric_limits<Real>::max_exponent - 1;
  // +/- 2^-f are subnormal; classification must retain their adjacent values.
  const auto q = make_q<std::int8_t, Real>(f, {-2, 2});
  CHECK(q);
  const Real step = std::ldexp(Real{1}, -f);
  const Real midpoint = std::ldexp(Real{1}, -f - 1);
  for (const int sign : {-1, 1}) {
    const Real tie = static_cast<Real>(sign) * midpoint;
    const Real toward_zero = std::nextafter(tie, Real{0});
    const Real away_from_zero = std::nextafter(tie, static_cast<Real>(sign) * step);
    CHECK(q->quantize(toward_zero).value() == 0);
    CHECK(q->quantize(tie).value() == sign);
    CHECK(q->quantize(away_from_zero).value() == sign);
    CHECK(q->dequantize(sign).value() == static_cast<Real>(sign) * step);
  }
}

int main() {
  extreme_grid_midpoints<float>();
  extreme_grid_midpoints<double>();
  all_codes<std::int8_t>(0);
  all_codes<std::uint8_t>(7);
  all_codes<std::int16_t>(8);
  all_codes<std::uint16_t>(15);
  reference_samples<std::int8_t, float>(0, 0x502202);
  reference_samples<std::uint8_t, float>(127, 0x502203);
  reference_samples<std::int16_t, float>(8, 0x502204);
  reference_samples<std::uint16_t, float>(16, 0x502205);
  reference_samples<std::int32_t, double>(0, 0x502206);
  reference_samples<std::uint32_t, double>(1023, 0x502207);
  reference_samples<std::int32_t, float>(16, 0x502208, {-16777216, 16777216});
  sampled_32bit_roundtrip();
  auto cfg = make_q<std::int16_t>(4);
  CHECK(cfg);
  for (int twice = -50; twice <= 50; ++twice) {
    auto x = static_cast<float>(twice) / 32.0f;
    auto v = cfg->quantize(x);
    CHECK(v && *v == reference_round_half_away(twice));
  }
  CHECK(cfg->quantize(std::numeric_limits<float>::quiet_NaN()).error() == error::non_finite);
  CHECK(cfg->quantize_saturated(std::numeric_limits<float>::infinity()).error() == error::non_finite);
  CHECK(cfg->quantize_saturated(-std::numeric_limits<float>::infinity()).error() == error::non_finite);
  auto full32 = make_q<std::uint32_t, double>(0);
  CHECK(full32);
  CHECK(full32->dequantize(std::uint64_t{4294967295}).value() == 4294967295.0);
  CHECK(full32->quantize(4294967295.0).value() == UINT32_MAX);
  auto partial32 = make_q<std::uint32_t>(4, {4294963200U, 4294967295U});
  CHECK(!partial32 && partial32.error() == error::unsupported_grid);
  auto partial32double = make_q<std::uint32_t, double>(4, {4294963200U, 4294967295U});
  CHECK(partial32double);
  CHECK(partial32double->quantize(4294963200.0 / 16).value() == 4294963200U);
}
