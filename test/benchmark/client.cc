/// \brief To create a basic command line program.

#include <benchmark/benchmark.h>

#include <array>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <sstream>
#include <thread>

#include "ivshm_interface/ivshm_api.h"
#include "ivshm_interface/ivshm_topic_defined.h"
#include "slog/slog.hpp"

const auto kExampleTag{"example.client"};
[[maybe_unused]] constexpr auto kRawSize{1024};

// auto GetIpc() -> ivshm::ChanImpl* {
//     std::once_flag flag;
//     static auto* ipc = ivshm::ChanImpl::instance();
//     std::call_once(flag, [&]() {
//       constexpr auto kInitSize{1024};
//       auto ret = ipc->Inited(ivshm::topic::kAegis, kInitSize, ivshm::kWmode);
//       if (!ret) {
//         std::cout << "ipc_w Inited failed: " << ret << std::endl;
//         std::exit(-1);
//       }
//     });
//     return ipc;
//   }

// #define NO_BENCHMARK

#ifdef NO_BENCHMARK
bool flag = true;

auto main() -> int {  // NOLINT
  SLOG_DEFAULT_LEVEL(slog::SlogLevel::INFO);
  auto *ipc_w = GetIpc();
  const int timeout = 1000 * 1000;  // NOLINT
  size_t raw_size = 0;              // NOLINT
  static std::uint64_t g_times{0};
  const int retry_count = 5;
  while (flag) {
    // for (int i = 0; i < 2; i++) {
    try {
      std::stringstream sstream;
      g_times++;
      sstream << g_times << "[" << ivshm::topic::EnumToString(ivshm::topic::kAegis) << "]";
      auto smsg = sstream.str();
      auto resp =
          ipc_w->Send(smsg.size(), const_cast<char *>(smsg.c_str()), timeout).value_or(ivshm::ErrCode::kSuccess);
      if (resp == ivshm::ErrCode::kServicePrepareFailed) {
        // SLOG_ERROR(kExampleTag, "ErrorCode [%d]", resp.value());
        std::cout << "ErrorCode: " << resp << std::endl;
        return 1;
      }
      SLOG_INFO(kExampleTag, "ErrorCode [%d]", resp);
      char msg[1024] = {0};  // NOLINT
      memset(msg, 0, raw_size);
      for (int j = 0; j < retry_count; j++) {
        resp = ipc_w->Recv(&raw_size, msg, 1000).value_or(ivshm::ErrCode::kSuccess);  // NOLINT
        if (resp != ivshm::ErrCode::kSuccess) {
          SLOG_ERROR(kExampleTag, "Recv failed ErrCode[%d]", resp);
          std::this_thread::sleep_for(std::chrono::milliseconds(1));
          continue;
        }
        SLOG_INFO(kExampleTag, "size = %d, msg : %s", raw_size, msg);
        break;
      }
      g_times = atoi(msg);
      raw_size = 0;
    } catch (std::exception &e) {
      std::cout << e.what() << std::endl;
    }
  }
  std::cout << "My Sample Client: Exit" << std::endl;
  return 0;
}

#else
auto BmSend(benchmark::State& state) -> void {
  constexpr auto kInitSize{1024};
  SLOG_DEFAULT_LEVEL(slog::SlogLevel::ERR);
  auto* ipc_w = ivshm::ChanImpl::instance();
  ;
  auto ret = ipc_w->Inited(ivshm::topic::kAegis, kInitSize, ivshm::kWmode);
  if (!ret) {
    std::cout << "ipc_w Inited failed: " << ret << std::endl;
    std::exit(-1);
  }
  const int timeout = 1000 * 1000;  // NOLINT
  static std::uint64_t g_times{0};
  static std::array<char, 1024 * 1024> smsg{};
  for (auto _ : state) {
    // std::stringstream sstream;
    // g_times++;
    // sstream << g_times << "[" << ivshm::topic::EnumToString(ivshm::topic::kAegis) << "]";
    // auto smsg = sstream.str();

    auto resp = ipc_w->Send(smsg.size(), const_cast<char*>(smsg.data()), timeout).value_or(ivshm::ErrCode::kSuccess);
    if (resp == ivshm::ErrCode::kServicePrepareFailed) {
      // SLOG_ERROR(kExampleTag, "ErrorCode [%d]", resp.value());
      std::cout << "ErrorCode: " << resp << std::endl;
      break;
      ;
    }
    SLOG_INFO(kExampleTag, "ErrorCode [%d]", resp);
  }
  std::this_thread::sleep_for(std::chrono::milliseconds(1));
}

BENCHMARK(BmSend);

BENCHMARK_MAIN();
#endif