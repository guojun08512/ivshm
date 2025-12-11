/// \brief To create a basic command line program.
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <thread>

#include "ivshm_interface/ivshm_api.h"
#include "ivshm_interface/ivshm_topic_defined.h"
#include "slog/slog.hpp"

namespace {
[[maybe_unused]] const auto kExampleTag{"example.server"};
[[maybe_unused]] constexpr auto kRawSize{1024};

constexpr auto kRecvTimes{100000};

bool flag = true;
void HandleSignal(int signal) {
  if (signal == SIGINT) {
    // for(auto& item: global_logger) {
    //   item->flush();
    // }
    flag = false;
  }
}


auto ThreadRecv(ivshm::topic::Topic topic_id, size_t cap, ivshm::RWMode mode) -> void {
  auto topic_str = ivshm::topic::EnumToShortString(topic_id);
  size_t raw_size = 0;  // NOLINT
  auto ipc_r = ivshm::ChannelMgr::instance()->GetChannel(topic_id, cap, mode);
  if (ipc_r == nullptr) {
    SLOG_ERROR("example.service", "ipc init failed");
    std::exit(0);
    return;
  }

  const int timeout = 1000;  // NOLINT
  [[maybe_unused]] std::uint64_t g_times{0};
  [[maybe_unused]] std::uint64_t recv_times{0};
  while (flag) {
    raw_size = 0;
    char msg[kRawSize] = {0};  // NOLINT
    memset(msg, 0, kRawSize);
    auto resp = ipc_r->Recv(&raw_size, msg, 1000);  // NOLINT
    if (resp.has_value()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      SLOG_ERROR("example.service", "[%s] recv error: %d", topic_str.c_str(), resp.value());
      continue;
    }
    recv_times++;
    g_times = atoi(msg);
    std::stringstream sstream;
    sstream << g_times;
    auto smsg = sstream.str();
    ipc_r->Send(smsg.size(), const_cast<char*>(smsg.c_str()), timeout);
    // SLOG_INFO(kExampleTag, "[%s] size = %d, msg : %s", topic_str.c_str(), smsg.size(), msg);
    if (recv_times >= kRecvTimes) {
      break;
    }
  }
  ipc_r->UnInited();
  std::cout << "exitxxxxxxxxxxxxxxxxxxxxxxxxxxxx[" << topic_str << "] times:" << recv_times << std::endl;
}
}  // namespace

auto main(int argc, char** argv) -> int {  // NOLINT
  constexpr auto kTopicCount = 5;
  std::signal(SIGINT, HandleSignal);
  printf("My Sample Service: Main: Entry\n");
  SLOG_DEFAULT_LEVEL(slog::SlogLevel::INFO);

  // auto th1 = std::thread(ThreadRecv, ivshm::topic::Topic::kAegis, 0, ivshm::RWMode::kRmode);
  // auto th2 = std::thread(ThreadRecv, ivshm::topic::Topic::kEagle, 0, ivshm::RWMode::kRmode);
  // auto th3 = std::thread(ThreadRecv, ivshm::topic::Topic::kLighning, 0, ivshm::RWMode::kRmode);
  // auto th4 = std::thread(ThreadRecv, ivshm::topic::Topic::kHera, 0, ivshm::RWMode::kRmode);
  // auto th5 = std::thread(ThreadRecv, ivshm::topic::Topic::kOlympus, 0, ivshm::RWMode::kRmode);

  // th1.join();
  // th2.join();
  // th3.join();
  // th4.join();
  // th5.join();

  std::vector<std::thread> threads;
  threads.reserve(kTopicCount);
  for (int i = 0; i < kTopicCount; ++i) {
    threads.emplace_back(ThreadRecv, static_cast<ivshm::topic::Topic>(i), 0, ivshm::RWMode::kRmode);
  }

  for (auto& thread : threads) {
    thread.join();
  }

  printf("My Sample Service: Main: Exit\n");
  return 0;
}
