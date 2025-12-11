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

TEST(Ivshm, PubSubEcho) {  // NOLINT
  constexpr auto kMsg{std::string_view{"abcdefghijklmnopqrstuvwxyz._0123456789"}};
  constexpr auto kTimeout{1000};
  SLOG_DEFAULT_LEVEL(slog::SlogLevel::WARN);
  constexpr auto kBufferSize{1024};
  std::array<char, kBufferSize> buffer{};
  size_t raw_size{0UL};
  auto *ipc = ivshm::ChanImpl::instance();
  auto status = ipc->Inited(ivshm::topic::kHera, raw_size);
  ipc->Pub(kMsg.size(), const_cast<char *>(kMsg.data()), kTimeout);
  EXPECT_EQ(status, true);
  ipc->Sub(&raw_size, buffer.data(), -1);
  EXPECT_EQ(status, true);
  EXPECT_EQ(kMsg, buffer.data());
  EXPECT_EQ(kMsg.size(), raw_size);
}

}  // namespace ivshm