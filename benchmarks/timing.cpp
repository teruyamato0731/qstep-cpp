#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string_view>

#include "probe.hpp"

namespace {

using namespace qstep_bench;
constexpr int sample_count = 4096;
constexpr int batches = 128;
constexpr int repeats = 7;
constexpr qstep::code_range<Rep> codes{-2048, 2047};

template <qstep::method Method>
auto make_rule(std::string_view selection) {
  constexpr auto q = qstep::make_q<Rep>(8, codes);
  constexpr auto scaled = qstep::make_scaled<Rep>(1.0f / 256, 0.0f, codes);
  constexpr auto range = qstep::make_range<Rep>(-8.0f, 2047.0f / 256, codes);
  static_assert(q && scaled && range);
  if constexpr (Method == qstep::method::q_format) {
    return *q;
  } else if constexpr (Method == qstep::method::scaled) {
    return *scaled;
  } else if constexpr (Method == qstep::method::range) {
    return *range;
  } else {
    using Dynamic = qstep::quantizer<Rep, Real>;
    if (selection == "q") return Dynamic{*q};
    if (selection == "scaled") return Dynamic{*scaled};
    if (selection == "range") return Dynamic{*range};
    std::abort();
  }
}

template <class Operation>
void measure(const char* label, Operation operation) {
  std::array<double, repeats> times{};
  long long checksum = 0;
  for (int repeat = 0; repeat < repeats; ++repeat) {
    long long sum = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int batch = 0; batch < batches; ++batch) {
      for (int i = 0; i < sample_count; ++i) sum += operation(i);
    }
    const auto elapsed = std::chrono::steady_clock::now() - start;
    times[repeat] = std::chrono::duration<double, std::nano>(elapsed).count() /
                    (sample_count * batches);
    checksum += sum;
  }
  std::sort(times.begin(), times.end());
  std::printf("%s median %.3f ns/call, range %.3f..%.3f, checksum %lld\n",
              label, times[repeats / 2], times.front(), times.back(), checksum);
}

int sample_code(int i) { return (i * 4051 % sample_count) + codes.min; }

}  // namespace

int main(int argc, char** argv) {
  const auto rule =
      make_rule<QSTEP_PROBE_METHOD>(argc > 1 ? std::string_view{argv[1]} : "q");
  std::array<int, sample_count> inputs{};
  std::array<Real, sample_count> values{};
  std::array<Real, sample_count> saturated{};
  for (int i = 0; i < sample_count; ++i) {
    const int code = sample_code(i);
    inputs[i] = code;
    values[i] = static_cast<Real>(code) / 256.0f;
    saturated[i] = i % 2 == 0 ? values[i] : values[i] + 32.0f;
    const auto a = encode(rule, values[i]);
    const auto b = decode(rule, code);
    const auto c = encode_saturated(rule, saturated[i]);
    if (!a || *a != code || !b || *b != values[i] || !c ||
        *c != (i % 2 == 0 ? code : codes.max)) {
      return 1;
    }
  }

  if (argc > 2 && std::string_view{argv[2]} == "--check") return 0;

  std::printf("sizeof(rule) %zu bytes\n", sizeof(rule));
  measure("encode", [&](int i) {
    const auto result = encode(rule, values[i]);
    if (!result) std::abort();
    return *result;
  });
  measure("decode", [&](int i) {
    const auto result = decode(rule, inputs[i]);
    if (!result) std::abort();
    return static_cast<int>(*result * 256);
  });
  measure("saturating encode", [&](int i) {
    const auto result = encode_saturated(rule, saturated[i]);
    if (!result) std::abort();
    return *result;
  });
}
