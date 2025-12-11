#include "gtest/gtest.h"
#include "slog/slog.hpp"

auto main(int argc, char **argv) -> int {
  SLOG_DEFAULT_LEVEL(slog::TRACE);
  ::testing::InitGoogleTest(&argc, argv);
  return RUN_ALL_TESTS();
}
