#pragma once

#include <algorithm>
#include <cmath>
#include <concepts>
#include <cstdint>
#include <expected>
#include <limits>
#include <type_traits>
#include <utility>
#include <variant>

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
constexpr std::expected<Rep, error> round_zero_based_to_code(Real coordinate,
                                                             Rep lo,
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
  // Q and scaled coordinates are measured from zero. Keep this constexpr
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
template <class Real, class Scale>
using deduced_real = std::conditional_t<std::is_void_v<Real>, Scale, Real>;

template <class Real, class Scale, class Offset>
concept interval_inputs =
    supported_real<deduced_real<Real, Scale>> &&
    ((std::is_void_v<Real> && std::same_as<Scale, Offset>) ||
     (!std::is_void_v<Real> && real_input<Scale, Real> &&
      real_input<Offset, Real>));

template <class T>
constexpr T magnitude(T x) noexcept {
  return x < T(0) ? -x : x;
}

template <class Real>
constexpr Real mul_add_separate(Real a, Real b, Real c) noexcept {
  if consteval {
    const Real product = a * b;
    return product + c;
  } else {
    // The rounded product is part of the grid definition, even when the
    // consumer builds with floating-point contraction enabled.
    volatile Real product = a * b;
    return product + c;
  }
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
    return detail::round_zero_based_to_code<Rep>(x * inv_, codes_.min,
                                                 codes_.max);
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
template <class Rep, class Real = void, class Scale, class Offset = Scale>
  requires detail::supported_rep<Rep> &&
           detail::interval_inputs<Real, Scale, Offset>
[[nodiscard]] constexpr auto make_scaled(Scale scale, Offset offset = {},
                                         code_range<Rep> codes = {}) noexcept
    -> std::expected<
        quantizer<Rep, detail::deduced_real<Real, Scale>, method::scaled>,
        error>;

template <class Rep, class Real>
  requires detail::supported_rep<Rep> && detail::supported_real<Real>
class quantizer<Rep, Real, method::scaled> {
 public:
  quantizer() = delete;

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
    if (!std::in_range<Rep>(code)) return std::unexpected(error::invalid_code);
    const Rep q = static_cast<Rep>(code);
    if (q < codes_.min || q > codes_.max) {
      return std::unexpected(error::invalid_code);
    }
    if (q == codes_.min) return low_;
    if (q == codes_.max) return high_;
    const Real value =
        detail::mul_add_separate(static_cast<Real>(q), scale_, offset_);
    if (!std::isfinite(value)) return std::unexpected(error::numeric_failure);
    return value;
  }

  [[nodiscard]] constexpr Real resolution() const noexcept { return scale_; }
  [[nodiscard]] constexpr Real value_min() const noexcept { return low_; }
  [[nodiscard]] constexpr Real value_max() const noexcept { return high_; }
  [[nodiscard]] constexpr Rep code_min() const noexcept { return codes_.min; }
  [[nodiscard]] constexpr Rep code_max() const noexcept { return codes_.max; }

 private:
  template <class R, class T, class S, class B>
    requires detail::supported_rep<R> && detail::interval_inputs<T, S, B>
  friend constexpr auto make_scaled(S, B, code_range<R>) noexcept
      -> std::expected<quantizer<R, detail::deduced_real<T, S>, method::scaled>,
                       error>;

  constexpr quantizer(code_range<Rep> codes, Real scale, Real offset, Real low,
                      Real high) noexcept
      : codes_(codes), scale_(scale), offset_(offset), low_(low), high_(high) {}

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
    return detail::round_zero_based_to_code<Rep>((x - offset_) / scale_,
                                                 codes_.min, codes_.max);
  }

  code_range<Rep> codes_;
  Real scale_;
  Real offset_;
  Real low_;
  Real high_;
};

template <class Rep, class Real, class Scale, class Offset>
  requires detail::supported_rep<Rep> &&
           detail::interval_inputs<Real, Scale, Offset>
[[nodiscard]] constexpr auto make_scaled(Scale scale, Offset offset,
                                         code_range<Rep> codes) noexcept
    -> std::expected<
        quantizer<Rep, detail::deduced_real<Real, Scale>, method::scaled>,
        error> {
  using R = detail::deduced_real<Real, Scale>;
  using Limits = std::numeric_limits<R>;
  if (codes.min >= codes.max) return std::unexpected(error::invalid_code_range);
  const R step = static_cast<R>(scale);
  const R bias = static_cast<R>(offset);
  if (!(step > R(0) && std::isfinite(step) && std::isfinite(bias))) {
    return std::unexpected(error::invalid_parameters);
  }

  const auto lo = static_cast<std::int64_t>(codes.min);
  const auto hi = static_cast<std::int64_t>(codes.max);
  const auto coordinate =
      std::max(detail::magnitude(lo), detail::magnitude(hi));
  constexpr auto coordinate_limit = std::int64_t{1} << (Limits::digits - 1);
  constexpr R exponent_margin = Limits::max() / R(4);
  if (coordinate > coordinate_limit ||
      detail::magnitude(bias) > exponent_margin ||
      step > exponent_margin / static_cast<R>(coordinate)) {
    return std::unexpected(error::unsupported_grid);
  }
  const R low = detail::mul_add_separate(static_cast<R>(lo), step, bias);
  const R high = detail::mul_add_separate(static_cast<R>(hi), step, bias);
  const R magnitude = std::max({detail::magnitude(low), detail::magnitude(high),
                                detail::magnitude(bias)});
  // Keep both offset-related rounding and subnormal spacing below one step.
  const R min_step = std::max(R(4) * Limits::denorm_min(),
                              (R(4) * Limits::epsilon()) * magnitude);
  if (!(std::isfinite(low) && std::isfinite(high) && low < high &&
        step >= min_step)) {
    return std::unexpected(error::unsupported_grid);
  }
  return quantizer<Rep, R, method::scaled>{codes, step, bias, low, high};
}

template <class Rep, class Real = void, class Low, class High>
  requires detail::supported_rep<Rep> &&
           detail::interval_inputs<Real, Low, High>
[[nodiscard]] constexpr auto make_range(Low low, High high,
                                        code_range<Rep> codes = {}) noexcept
    -> std::expected<
        quantizer<Rep, detail::deduced_real<Real, Low>, method::range>, error>;

template <class Rep, class Real>
  requires detail::supported_rep<Rep> && detail::supported_real<Real>
class quantizer<Rep, Real, method::range> {
 public:
  quantizer() = delete;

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
    if (!std::in_range<Rep>(code)) return std::unexpected(error::invalid_code);
    const Rep q = static_cast<Rep>(code);
    if (q < codes_.min || q > codes_.max) {
      return std::unexpected(error::invalid_code);
    }
    if (q == codes_.min) return low_;
    if (q == codes_.max) return high_;
    using W = detail::work_int<Rep>;
    const W delta = static_cast<W>(q) - static_cast<W>(codes_.min);
    const Real fraction = static_cast<Real>(delta) / span_;
    const Real value = detail::mul_add_separate(fraction, width_, low_);
    if (!std::isfinite(value)) return std::unexpected(error::numeric_failure);
    return value;
  }

  [[nodiscard]] constexpr Real resolution() const noexcept { return step_; }
  [[nodiscard]] constexpr Real value_min() const noexcept { return low_; }
  [[nodiscard]] constexpr Real value_max() const noexcept { return high_; }
  [[nodiscard]] constexpr Rep code_min() const noexcept { return codes_.min; }
  [[nodiscard]] constexpr Rep code_max() const noexcept { return codes_.max; }

 private:
  template <class R, class T, class L, class H>
    requires detail::supported_rep<R> && detail::interval_inputs<T, L, H>
  friend constexpr auto make_range(L, H, code_range<R>) noexcept
      -> std::expected<quantizer<R, detail::deduced_real<T, L>, method::range>,
                       error>;

  constexpr quantizer(code_range<Rep> codes, Real low, Real high, Real width,
                      Real span, Real step) noexcept
      : codes_(codes),
        low_(low),
        high_(high),
        width_(width),
        span_(span),
        step_(step) {}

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

    const Real coordinate = ((x - low_) / width_) * span_;
    if (!(coordinate >= Real(0) && coordinate <= span_)) {
      return std::unexpected(error::numeric_failure);
    }
    using W = detail::work_int<Rep>;
    // The factory guarantees an exact span in Real. Work integers can hold
    // both the relative coordinate and the final code without narrowing.
    const W whole = static_cast<W>(coordinate);
    const Real fraction = coordinate - static_cast<Real>(whole);
    W code = static_cast<W>(codes_.min) + whole;
    // Half-away is relative to zero in the final code, not the lower endpoint.
    if (fraction > Real(0.5) || (fraction == Real(0.5) && code >= 0)) ++code;
    return static_cast<Rep>(code);
  }

  code_range<Rep> codes_;
  Real low_;
  Real high_;
  Real width_;
  Real span_;
  Real step_;
};

template <class Rep, class Real, class Low, class High>
  requires detail::supported_rep<Rep> &&
           detail::interval_inputs<Real, Low, High>
[[nodiscard]] constexpr auto make_range(Low low, High high,
                                        code_range<Rep> codes) noexcept
    -> std::expected<
        quantizer<Rep, detail::deduced_real<Real, Low>, method::range>, error> {
  using R = detail::deduced_real<Real, Low>;
  using Limits = std::numeric_limits<R>;
  if (codes.min >= codes.max) return std::unexpected(error::invalid_code_range);

  const R a = static_cast<R>(low);
  const R b = static_cast<R>(high);
  if (!(std::isfinite(a) && std::isfinite(b) && a < b)) {
    return std::unexpected(error::invalid_parameters);
  }
  using W = detail::work_int<Rep>;
  const W delta = static_cast<W>(codes.max) - static_cast<W>(codes.min);
  constexpr auto coordinate_limit = std::int64_t{1} << (Limits::digits - 1);
  constexpr R exponent_margin = Limits::max() / R(4);
  if (delta > coordinate_limit || detail::magnitude(a) > exponent_margin ||
      detail::magnitude(b) > exponent_margin) {
    return std::unexpected(error::unsupported_grid);
  }
  const R width = b - a;
  const R span = static_cast<R>(delta);
  const R step = width / span;
  const R magnitude =
      std::max({detail::magnitude(a), detail::magnitude(b), width});
  const R min_step = std::max(R(4) * Limits::denorm_min(),
                              (R(4) * Limits::epsilon()) * magnitude);
  if (!(std::isfinite(width) && width > R(0) && std::isfinite(step) &&
        step >= min_step)) {
    return std::unexpected(error::unsupported_grid);
  }
  return quantizer<Rep, R, method::range>{codes, a, b, width, span, step};
}

// Runtime selection of a validated quantization rule. No allocation or
// unchecked construction; the alternatives contain only scalar values.
template <class Rep, class Real>
  requires detail::supported_rep<Rep> && detail::supported_real<Real>
class quantizer<Rep, Real, method::dynamic> {
 public:
  quantizer() = delete;
  constexpr quantizer(const quantizer&) noexcept = default;
  constexpr quantizer(quantizer&&) noexcept = default;
  constexpr quantizer& operator=(const quantizer&) noexcept = default;
  constexpr quantizer& operator=(quantizer&&) noexcept = default;

  template <method M>
    requires(M == method::q_format || M == method::scaled || M == method::range)
  constexpr quantizer(const quantizer<Rep, Real, M>& rule) noexcept
      : rule_(rule) {}

  template <method M>
    requires(M == method::q_format || M == method::scaled || M == method::range)
  constexpr quantizer& operator=(const quantizer<Rep, Real, M>& rule) noexcept {
    rule_.template emplace<quantizer<Rep, Real, M>>(rule);
    return *this;
  }

  template <class X>
    requires detail::real_input<std::remove_cvref_t<X>, Real>
  [[nodiscard]] constexpr std::expected<Rep, error> quantize(
      X x) const noexcept {
    return std::visit([x](const auto& rule) { return rule.quantize(x); },
                      rule_);
  }

  template <class X>
    requires detail::real_input<std::remove_cvref_t<X>, Real>
  [[nodiscard]] constexpr std::expected<Rep, error> quantize_saturated(
      X x) const noexcept {
    return std::visit(
        [x](const auto& rule) { return rule.quantize_saturated(x); }, rule_);
  }

  template <detail::integer_input I>
  [[nodiscard]] constexpr std::expected<Real, error> dequantize(
      I code) const noexcept {
    return std::visit(
        [code](const auto& rule) { return rule.dequantize(code); }, rule_);
  }

  [[nodiscard]] constexpr Real resolution() const noexcept {
    return std::visit([](const auto& rule) { return rule.resolution(); },
                      rule_);
  }
  [[nodiscard]] constexpr Real value_min() const noexcept {
    return std::visit([](const auto& rule) { return rule.value_min(); }, rule_);
  }
  [[nodiscard]] constexpr Real value_max() const noexcept {
    return std::visit([](const auto& rule) { return rule.value_max(); }, rule_);
  }
  [[nodiscard]] constexpr Rep code_min() const noexcept {
    return std::visit([](const auto& rule) { return rule.code_min(); }, rule_);
  }
  [[nodiscard]] constexpr Rep code_max() const noexcept {
    return std::visit([](const auto& rule) { return rule.code_max(); }, rule_);
  }

 private:
  using storage = std::variant<quantizer<Rep, Real, method::q_format>,
                               quantizer<Rep, Real, method::scaled>,
                               quantizer<Rep, Real, method::range>>;
  // Every alternative has nonthrowing scalar copy/move operations, so
  // construction and reassignment cannot leave the variant valueless.
  storage rule_;
};
}  // namespace qstep
