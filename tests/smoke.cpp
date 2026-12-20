#include <cstdio>
#include <expected>
#include <qstep/qstep.hpp>

static_assert(__cplusplus > 202002L);
constexpr std::expected<int, int> success{42};
constexpr std::expected<int, int> failure{std::unexpected{7}};
static_assert(success.has_value() && *success == 42);
static_assert(!failure.has_value() && failure.error() == 7);

int main() {
#ifdef _GLIBCXX_RELEASE
  std::printf("libstdc++ %d (%d)\n", _GLIBCXX_RELEASE, __GLIBCXX__);
#elif defined(_LIBCPP_VERSION)
  std::printf("libc++ %d\n", _LIBCPP_VERSION);
#endif
  std::printf("std::expected feature macro: %ld\n",
              static_cast<long>(__cpp_lib_expected));
  return 0;
}
