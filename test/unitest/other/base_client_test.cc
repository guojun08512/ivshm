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

TEST(Ivshm, Client) {  // NOLINT
  constexpr auto kMsg{std::string_view{"abcdefghijklmnopqrstuvwxyz._0123456789"}};
  constexpr auto kTimeout{1000};
  SLOG_DEFAULT_LEVEL(slog::SlogLevel::WARN);
  // child process run
  // client
  constexpr auto kBufferSize{1024};
  std::array<char, kBufferSize> buffer{};
  auto *ipc = ivshm::ChanImpl::instance();
  size_t raw_size = 0;  // NOLINT
  auto status = ipc->Inited(ivshm::topic::kAegis, raw_size);
  EXPECT_EQ(status, true);
  status = ipc->Send(kMsg.size(), const_cast<char *>(kMsg.data()), kTimeout);
  ipc->RLockFree();
  EXPECT_EQ(status, true);
  ipc->WLock();
  status = ipc->Recv(&raw_size, buffer.data(), kTimeout);
  EXPECT_EQ(status, true);
  EXPECT_EQ(kMsg, buffer.data());
  EXPECT_EQ(kMsg.size(), raw_size);
}

}  // namespace ivshm