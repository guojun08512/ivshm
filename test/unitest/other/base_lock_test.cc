#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <sys/types.h>

#include <array>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <thread>

#include "ivshm_interface/ivshm_api.h"
#include "ivshm_interface/ivshm_topic_defined.h"
#include "slog/slog.hpp"

namespace ivshm {

TEST(Ivshm, WlockRlockfree) {  // NOLINT
  SLOG_DEFAULT_LEVEL(slog::SlogLevel::WARN);
  auto raw_size{0UL};
  auto *ipc = ivshm::ChanImpl::instance();
  auto status = ipc->Inited(ivshm::topic::kEagle, raw_size);
  status = ipc->RLockFree();
  EXPECT_EQ(status, true);
  status = ipc->WLock();
  EXPECT_EQ(status, true);
}

}  // namespace ivshm