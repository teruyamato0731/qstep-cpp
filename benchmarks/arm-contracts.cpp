#include <cstdint>

#include "qstep/qstep.hpp"

constexpr auto fixed = qstep::make_q<std::int16_t>(8);
static_assert(fixed && fixed->quantize(1.5f).value() == 384);
static_assert(fixed->dequantize(384).value() == 1.5f);

constexpr auto scaled = qstep::make_scaled<std::int16_t>(0.125f, -1.0f);
static_assert(scaled && scaled->quantize(1.5f).value() == 20);
static_assert(scaled->dequantize(20).value() == 1.5f);

constexpr auto range = qstep::make_range<std::uint16_t>(0.0f, 3.3f, {0, 4095});
static_assert(range && range->quantize(1.65f).value() == 2048);
static_assert(range->dequantize(4095).value() == 3.3f);

constexpr qstep::quantizer<std::int16_t> dynamic = *scaled;
static_assert(dynamic.quantize(1.5f).value() == 20);
static_assert(dynamic.dequantize(20).value() == 1.5f);

constexpr auto wide = qstep::make_q<std::int32_t, double>(12);
static_assert(wide && wide->quantize(1.5).value() == 6144);
static_assert(wide->dequantize(6144).value() == 1.5);
