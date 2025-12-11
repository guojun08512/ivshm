// #include <gmock/gmock.h>
// #include <gtest/gtest.h>
// #include <sys/types.h>
// #include <unistd.h>

// #include <array>
// #include <chrono>
// #include <cstdlib>
// #include <iostream>
// #include <string>
// #include <string_view>
// #include <thread>

// #include "ivshm_interface/ivshm_api.h"
// #include "ivshm_interface/ivshm_topic_defined.h"
// #include "slog/slog.hpp"

// namespace ivshm {

// TEST(Ivshm, WlockRlockfree) {  // NOLINT
//   SLOG_DEFAULT_LEVEL(slog::SlogLevel::WARN);
//   auto pid = fork();
//   if (pid == -1) {
//     std::cerr << "fork failed\n";
//     std::exit(-1);
//   } else if (pid == 0) {
//     // child process run
//     // client
//     std::cerr << "child instance before\n";
//     auto *ipc = ivshm::ChanImpl::instance();
//     std::cerr << "child instance after\n";
//     size_t raw_size = 0;  // NOLINT
//     std::cerr << "child Inited before\n";
//     [[maybe_unused]] auto status = ipc->Inited(ivshm::topic::kAegis, raw_size);
//     std::cerr << "child Inited after\n";
//     std::this_thread::sleep_for(std::chrono::milliseconds(10));
//     std::cerr << "child WLock before\n";
//     ipc->WLock();
//     std::cerr << "child WLock after\n";
//     std::this_thread::sleep_for(std::chrono::milliseconds(10));
//     std::cerr << "child RLockFree before\n";
//     ipc->RLockFree();
//     std::cerr << "child RLockFree after\n";
//     std::cerr << "child exit before\n";
//     std::exit(0);
//     std::cerr << "child exit after\n";
//   } else {
//     // parent process run
//     // service
//     constexpr auto kBufferSize{1024};
//     [[maybe_unused]] std::array<char, kBufferSize> buffer{};
//     auto raw_size{0UL};
//     std::cerr << "parent instance before\n";
//     auto *ipc = ivshm::ChanImpl::instance();
//     std::cerr << "parent instance after\n";
//     std::cerr << "parent Inited before\n";
//     auto status = ipc->Inited(ivshm::topic::kAegis, raw_size);
//     EXPECT_EQ(status, true);
//     std::this_thread::sleep_for(std::chrono::milliseconds(50));
//     std::cerr << "parent Inited after\n";
//     std::cerr << "parent RLockFree before\n";
//     status = ipc->RLockFree();
//     EXPECT_EQ(status, true);
//     std::cerr << "parent RLockFree after\n";
//     std::cerr << "parent WLock before\n";
//     status = ipc->WLock();
//     std::cerr << "parent WLock after\n";
//     EXPECT_EQ(status, true);
//     std::cerr << "parent WlockRlockfree test alldone\n";
//     std::cerr << "parent ServiceClientEcho wait before\n";
//     [[maybe_unused]] auto w = wait(nullptr);
//     std::cerr << "parent ServiceClientEcho wait after\n";
//   }
// }

// }  // namespace ivshm