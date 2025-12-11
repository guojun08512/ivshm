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

namespace {
[[maybe_unused]] const auto kExampleTag{"example.client"};
[[maybe_unused]] constexpr auto kRawSize{1024};
constexpr auto kSendTimes{100000};

[[maybe_unused]] std::mutex g_mutex;
[[maybe_unused]] std::condition_variable g_cond;
bool flag = true;
const int timeout = 1000 * 1000;  // NOLINT
const int kRetryCount = 3;
char msg[1024] = {0};  // NOLINT
void HandleSignal(int signal) {
  if (signal == SIGINT) {
    flag = false;
  }
}

auto ThreadSend(ivshm::topic::Topic topic_id, size_t cap, ivshm::RWMode mode) -> void {
  auto ipc_w = ivshm::ChannelMgr::instance()->GetChannel(topic_id, cap, mode);
  if (ipc_w == nullptr) {
    std::cout << "ipc_w Inited failed: " << std::endl;
    std::exit(1);
  }
  std::uint64_t send_times{0};
  auto resp = ivshm::ErrCode::kSuccess;
  size_t raw_size = 0;              // NOLINT
  while (flag) {
    try {
      std::stringstream sstream;
      sstream << send_times;
      auto smsg = sstream.str();
        resp = ipc_w->Send(smsg.size(), const_cast<char *>(smsg.c_str()), timeout).value_or(ivshm::ErrCode::kSuccess);
      if (resp != ivshm::ErrCode::kSuccess) {
        std::cout << "ErrorCode: " << resp << std::endl;
        exit(-1);
      }
      send_times++;
      if (send_times >= kSendTimes) {
        printf("%s send times = %lu \n", ivshm::topic::EnumToString(topic_id).c_str(), send_times);
        break;
      }
      // memset(msg, 0, kRawSize);      
      for (int j = 0; j < kRetryCount; j++) {
          resp = ipc_w->Recv(&raw_size, msg, 1000).value_or(ivshm::ErrCode::kSuccess);  // NOLINT
        if (resp != ivshm::ErrCode::kSuccess) {
          std::this_thread::sleep_for(std::chrono::milliseconds(1));
          SLOG_INFO(kExampleTag, "XXXXXXXXXXXXXXXXX[%s] retry %d, resp = %d, times = %d", ivshm::topic::EnumToString(topic_id).c_str(), j, resp, send_times);
          // exit(-1);
          continue;
        }
        // SLOG_INFO(kExampleTag, "[%s]\tsize = %d, msg : %s", ivshm::topic::EnumToString(topic_id).c_str(), raw_size, msg);
        break;
      }
      raw_size = 0;
    } catch (std::exception &e) {
      std::cout << e.what() << std::endl;
    }
  }
}
}  // namespace

auto main() -> int {  // NOLINT
  std::signal(SIGINT, HandleSignal);
  constexpr auto kTopicCount = 5;
  SLOG_DEFAULT_LEVEL(slog::SlogLevel::INFO);

  // auto th1 = std::thread(ThreadSend, ivshm::topic::Topic::kAegis, 0, ivshm::RWMode::kRmode);
  // auto th2 = std::thread(ThreadSend, ivshm::topic::Topic::kEagle, 0, ivshm::RWMode::kRmode);
  // auto th3 = std::thread(ThreadSend, ivshm::topic::Topic::kLighning, 0, ivshm::RWMode::kWmode);
  // auto th4 = std::thread(ThreadSend, ivshm::topic::Topic::kHera, 0, ivshm::RWMode::kRmode);
  // auto th5 = std::thread(ThreadSend, ivshm::topic::Topic::kOlympus, 0, ivshm::RWMode::kRmode);

  // th1.join();
  // th2.join();
  // th3.join();
  // th4.join();
  // th5.join();

  std::vector<std::thread> threads;
  threads.reserve(kTopicCount);
  for (int i = 0; i < kTopicCount; ++i) {
    threads.emplace_back(ThreadSend, static_cast<ivshm::topic::Topic>(i), 0, ivshm::RWMode::kWmode);
  }

  for (auto& thread : threads) {
    thread.join();
  }

  std::cout << "My Sample Client: Exit" << std::endl;
  return 0;
}
