#include <gtest/gtest.h>

#include <qstep/qstep.hpp>

TEST(Foundation, BuildsWithCxx23) { EXPECT_GT(__cplusplus, 202002L); }
