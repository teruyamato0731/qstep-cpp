#pragma once

#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <expected>
#include <limits>
#include <type_traits>
#include <utility>

namespace qstep {

enum class method { dynamic, q_format, scaled, range };
enum class error {
  invalid_parameters,
  invalid_code_range,
  unsupported_grid,
  non_finite,
  out_of_range,
  invalid_code,
  numeric_failure,
};

template <class Rep>
struct code_range {
  Rep min = std::numeric_limits<Rep>::lowest();
  Rep max = std::numeric_limits<Rep>::max();
};

namespace detail {
template <class T>
concept supported_rep =
    std::same_as<T, std::int8_t> || std::same_as<T, std::uint8_t> ||
    std::same_as<T, std::int16_t> || std::same_as<T, std::uint16_t> ||
    std::same_as<T, std::int32_t> || std::same_as<T, std::uint32_t>;

template <class T>
concept supported_real =
    std::numeric_limits<T>::is_iec559 && std::numeric_limits<T>::radix == 2 &&
    ((std::same_as<T, float> && std::numeric_limits<T>::digits == 24 &&
      std::numeric_limits<T>::min_exponent == -125 &&
      std::numeric_limits<T>::max_exponent == 128) ||
     (std::same_as<T, double> && std::numeric_limits<T>::digits == 53 &&
      std::numeric_limits<T>::min_exponent == -1021 &&
      std::numeric_limits<T>::max_exponent == 1024));

template <class T>
concept integer_input =
    std::integral<T> && sizeof(T) <= sizeof(std::uint64_t) &&
    !std::same_as<T, bool> && !std::same_as<T, char> &&
    !std::same_as<T, wchar_t> && !std::same_as<T, char8_t> &&
    !std::same_as<T, char16_t> && !std::same_as<T, char32_t>;

template <class X, class R>
concept real_input =
    std::same_as<X, R> || (std::same_as<R, double> && std::same_as<X, float>);

template <class Rep>
using work_int =
    std::conditional_t<(sizeof(Rep) <= 2), std::int32_t, std::int64_t>;

template <class Rep, class Real>
constexpr std::expected<Rep, error> round_q_to_code(Real coordinate, Rep lo,
                                                    Rep hi) noexcept {
  using I = work_int<Rep>;
  constexpr int code_bits = sizeof(Rep) <= sizeof(std::uint16_t)
                                ? std::numeric_limits<std::uint16_t>::digits
                                : std::numeric_limits<std::uint32_t>::digits;
  // Twice the full unsigned code space: exact in Real and safely within I.
  constexpr Real coordinate_limit =
      static_cast<Real>(std::uint64_t{2} << code_bits);
  if (!(coordinate >= -coordinate_limit && coordinate <= coordinate_limit)) {
    return std::unexpected(error::numeric_failure);
  }
  // Q coordinates are already measured from zero. Keep this constexpr
  // on Clang/libstdc++ combinations that cannot constant-evaluate std::round.
  I rounded = static_cast<I>(coordinate);
  const Real fraction = coordinate - static_cast<Real>(rounded);
  if (fraction >= Real(0.5)) {
    ++rounded;
  } else if (fraction <= Real(-0.5)) {
    --rounded;
  }
  return static_cast<Rep>(
      std::clamp(rounded, static_cast<I>(lo), static_cast<I>(hi)));
}
}  // namespace detail

template <class Rep, class Real = float, method Method = method::dynamic>
  requires detail::supported_rep<Rep> && detail::supported_real<Real>
class quantizer;

template <class Rep, class Real = float, detail::integer_input F>
  requires detail::supported_rep<Rep> && detail::supported_real<Real>
[[nodiscard]] constexpr auto make_q(F fractional_bits,
                                    code_range<Rep> codes = {}) noexcept
    -> std::expected<quantizer<Rep, Real, method::q_format>, error>;

template <class Rep, class Real>
  requires detail::supported_rep<Rep> && detail::supported_real<Real>
class quantizer<Rep, Real, method::q_format> {
 public:
  quantizer() = delete;
  constexpr quantizer(const quantizer&) noexcept = default;
  constexpr quantizer(quantizer&&) noexcept = default;
  constexpr quantizer& operator=(const quantizer&) noexcept = default;
  constexpr quantizer& operator=(quantizer&&) noexcept = default;

  template <class X>
    requires detail::real_input<std::remove_cvref_t<X>, Real>
  [[nodiscard]] constexpr std::expected<Rep, error> quantize(
      X x) const noexcept {
    return encode(static_cast<Real>(x), false);
  }

  template <class X>
    requires detail::real_input<std::remove_cvref_t<X>, Real>
  [[nodiscard]] constexpr std::expected<Rep, error> quantize_saturated(
      X x) const noexcept {
    return encode(static_cast<Real>(x), true);
  }

  template <detail::integer_input I>
  [[nodiscard]] constexpr std::expected<Real, error> dequantize(
      I code) const noexcept {
    if (!std::in_range<Rep>(code)) {
      return std::unexpected(error::invalid_code);
    }
    const Rep q = static_cast<Rep>(code);
    if (q < codes_.min || q > codes_.max) {
      return std::unexpected(error::invalid_code);
    }
    if (q == codes_.min) return low_;
    if (q == codes_.max) return high_;
    const Real value = static_cast<Real>(q) * step_;
    if (!std::isfinite(value)) {
      return std::unexpected(error::numeric_failure);
    }
    return value;
  }

  [[nodiscard]] constexpr Real resolution() const noexcept { return step_; }
  [[nodiscard]] constexpr Real value_min() const noexcept { return low_; }
  [[nodiscard]] constexpr Real value_max() const noexcept { return high_; }
  [[nodiscard]] constexpr Rep code_min() const noexcept { return codes_.min; }
  [[nodiscard]] constexpr Rep code_max() const noexcept { return codes_.max; }

 private:
  template <class R, class T, detail::integer_input F>
    requires detail::supported_rep<R> && detail::supported_real<T>
  friend constexpr auto make_q(F, code_range<R>) noexcept
      -> std::expected<quantizer<R, T, method::q_format>, error>;

  constexpr quantizer(code_range<Rep> codes, Real step, Real inv, Real low,
                      Real high) noexcept
      : codes_(codes), step_(step), inv_(inv), low_(low), high_(high) {}

  [[nodiscard]] constexpr std::expected<Rep, error> encode(
      Real x, bool saturated) const noexcept {
    if (!std::isfinite(x)) return std::unexpected(error::non_finite);
    if (x < low_) {
      if (saturated) return codes_.min;
      return std::unexpected(error::out_of_range);
    }
    if (x > high_) {
      if (saturated) return codes_.max;
      return std::unexpected(error::out_of_range);
    }
    if (x == low_) return codes_.min;
    if (x == high_) return codes_.max;
    // The decoded endpoints are exact powers-of-two scalings of the codes.
    // For x strictly between them, x * inv_ is within the accepted code range.
    return detail::round_q_to_code<Rep>(x * inv_, codes_.min, codes_.max);
  }

  code_range<Rep> codes_;
  Real step_;
  Real inv_;
  Real low_;
  Real high_;
};

template <class Rep, class Real, detail::integer_input F>
  requires detail::supported_rep<Rep> && detail::supported_real<Real>
[[nodiscard]] constexpr auto make_q(F fractional_bits,
                                    code_range<Rep> codes) noexcept
    -> std::expected<quantizer<Rep, Real, method::q_format>, error> {
  if (codes.min >= codes.max) {
    return std::unexpected(error::invalid_code_range);
  }
  if constexpr (std::signed_integral<F>) {
    if (fractional_bits < 0) return std::unexpected(error::invalid_parameters);
  }
  // Compare in the original argument type before any narrowing conversion.
  if (std::cmp_greater_equal(fractional_bits,
                             std::numeric_limits<Real>::max_exponent)) {
    return std::unexpected(error::unsupported_grid);
  }
  const std::int64_t lower = static_cast<std::int64_t>(codes.min);
  const std::int64_t upper = static_cast<std::int64_t>(codes.max);
  // p <= 53: both the bound and all supported Rep values fit int64_t.
  constexpr std::int64_t bound = std::int64_t{1}
                                 << std::numeric_limits<Real>::digits;
  if (lower < -bound || upper > bound) {
    return std::unexpected(error::unsupported_grid);
  }
  const auto f = static_cast<unsigned>(fractional_bits);
  Real step = Real(1);
  Real inv = Real(1);
  for (unsigned i = 0; i < f; ++i) {
    step *= Real(0.5);
    inv *= Real(2);
  }
  const Real low = static_cast<Real>(codes.min) * step;
  const Real high = static_cast<Real>(codes.max) * step;
  if (!(step > Real(0) && std::isfinite(step) && std::isfinite(inv) &&
        std::isfinite(low) && std::isfinite(high) && low < high)) {
    return std::unexpected(error::unsupported_grid);
  }
  return quantizer<Rep, Real, method::q_format>{codes, step, inv, low, high};
}
}  // namespace qstep
