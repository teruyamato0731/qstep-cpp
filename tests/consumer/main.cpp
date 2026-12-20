#include <qstep/qstep.hpp>

#include <cstdint>

static_assert(__cplusplus > 202002L);
constexpr auto config = qstep::make_q<std::int16_t>(8);
static_assert(config.has_value());
static_assert(config->quantize(1.5f).value() == 384);
static_assert(config->dequantize(384).value() == 1.5f);

int main() {}
