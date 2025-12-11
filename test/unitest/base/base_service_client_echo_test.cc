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

TEST(Ivshm, ServiceClientEcho) {  // NOLINT
#if defined(IPC_OS_WINDOWS_)
  // todo nothing
#elif defined(IPC_OS_LINUX)
  constexpr auto kMsg{std::string_view{"abcdefghijklmnopqrstuvwxyz._0123456789"}};
  constexpr auto kTimeout{1000};
  SLOG_DEFAULT_LEVEL(slog::SlogLevel::WARN);
  auto pid = fork();
  if (pid == -1) {
    std::cerr << "fork failed\n";
    std::exit(-1);
  } else if (pid == 0) {
    // child process run
    // client
    auto *ipc = ivshm::ChanImpl::instance();
    size_t raw_size = 0;  // NOLINT
    [[maybe_unused]] auto status = ipc->Inited(ivshm::topic::kAegis, raw_size);
    std::this_thread::sleep_for(std::chrono::milliseconds(10));  // NOLINT
    status = ipc->Send(kMsg.size(), const_cast<char *>(kMsg.data()), kTimeout);
    ipc->WLock();
    std::exit(0);
  } else {
    // parent process run
    // service
    constexpr auto kBufferSize{1024};
    std::array<char, kBufferSize> buffer{};
    auto raw_size{0UL};
    auto *ipc = ivshm::ChanImpl::instance();
    auto status = ipc->Inited(ivshm::topic::kAegis, raw_size);
    EXPECT_EQ(status, true);
    while (true) {
      ipc->Recv(&raw_size, buffer.data(), kTimeout);
      if (raw_size == 0) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        continue;
      }
      break;
    }
    EXPECT_EQ(kMsg, buffer.data());
    EXPECT_EQ(kMsg.size(), raw_size);
    ipc->RLockFree();
    // [[maybe_unused]] auto w = wait(nullptr);
  }
#endif
}

}  // namespace ivshm