#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>
#include <memory>
#include <shared_mutex>
#include <sstream>
#include <thread>

#include "ivshm_interface/ivshm_api.h"
#include "slog/slog.hpp"

const int timeout = 50000;

// 统计 recv + send 时间
unsigned int run_count = 0;
unsigned int over_count = 0;
std::chrono::microseconds::rep timeMax = 0;
std::chrono::microseconds::rep timeMin = std::numeric_limits<std::chrono::microseconds::rep>::max();
std::chrono::microseconds::rep timeAvg = 0;
std::chrono::microseconds::rep timeSum = 0;

// 统计 recv 时间
std::chrono::microseconds::rep recvMax = 0;
std::chrono::microseconds::rep recvMin = std::numeric_limits<std::chrono::microseconds::rep>::max();
std::chrono::microseconds::rep recvSum = 0;
std::chrono::microseconds::rep recvAvg = 0;
unsigned int recvOverCount = 0;

// 统计 send 时间
std::chrono::microseconds::rep sendMax = 0;
std::chrono::microseconds::rep sendMin = std::numeric_limits<std::chrono::microseconds::rep>::max();
std::chrono::microseconds::rep sendSum = 0;
std::chrono::microseconds::rep sendAvg = 0;
unsigned int sendOverCount = 0;

// 开辟空间默认直接指定为32M
const size_t IVSHM_MEM_SIZE = 32 * 1024 * 1024;

int main(int argc, char *argv[]) {
  std::shared_ptr<ivshm::ChanImpl> pServer_r = nullptr;
  std::shared_ptr<ivshm::ChanImpl> pServer_w = nullptr;
  unsigned int BUFFER_SIZE = 0;
  unsigned int EXECUTION_COUNT = 0;
  unsigned int OVER_US = 0;

  std::cout << "microseconds::rep max = " << std::numeric_limits<std::chrono::microseconds::rep>::max() << std::endl;

  if (argc < 4) {
    std::cerr << "Usage: " << argv[0]
              << " <buffer_size_in_bytes> <repeat_count> "
                 "<threshold_in_microseconds>\n";
    return 1;
  }

  BUFFER_SIZE = std::atoi(argv[1]);
  if (BUFFER_SIZE == 0 || BUFFER_SIZE > 30 * 1024 * 1024 + 1) {
    std::cerr << "Invalid buffer size. Must be between 1 and 31,457,280.\n";
    return 1;
  }

  uint8_t *data = new uint8_t[BUFFER_SIZE];
  std::memset(data, 0, BUFFER_SIZE);
  size_t raw_size = 0;

  EXECUTION_COUNT = std::atoi(argv[2]);
  if (EXECUTION_COUNT == 0 || EXECUTION_COUNT > 50000 + 1) {
    std::cerr << "Invalid execution count . Must be between 1 and 50,000.\n";
    return 1;
  }

  OVER_US = std::atoi(argv[3]);
  if (OVER_US == 0) {
    std::cerr << "Invalid over us . Must be larger than 0.\n";
    return 1;
  }

  // 该通道用于服务端读
  pServer_r = ivshm::ChannelMgr::instance()->GetChannel(ivshm::topic::kAegis, IVSHM_MEM_SIZE, ivshm::kRmode);
  if (!pServer_r) {
    std::cout << "Error: " << __LINE__ << std::endl;
    return -1;
  }

  // 该通道用于服务端写
  pServer_w = ivshm::ChannelMgr::instance()->GetChannel(ivshm::topic::kEagle, IVSHM_MEM_SIZE, ivshm::kRmode);
  if (!pServer_w) {
    std::cout << "Error: " << __LINE__ << std::endl;
    return -1;
  }

  while (run_count < EXECUTION_COUNT) {
    auto start_all = std::chrono::high_resolution_clock::now();

    raw_size = 0;

    // === recv timing ===
    auto start_recv = std::chrono::high_resolution_clock::now();
    auto resp = pServer_r->Recv(&raw_size, data, timeout);  // NOLINT
    auto end_recv = std::chrono::high_resolution_clock::now();
    if (resp.has_value()) {
      std::this_thread::sleep_for(std::chrono::microseconds(1));
      continue;
    }
    auto recv_duration = std::chrono::duration_cast<std::chrono::microseconds>(end_recv - start_recv).count();

    // === send timing ===
    auto start_send = std::chrono::high_resolution_clock::now();
    pServer_w->Send(BUFFER_SIZE, data, timeout);
    auto end_send = std::chrono::high_resolution_clock::now();
    auto send_duration = std::chrono::duration_cast<std::chrono::microseconds>(end_send - start_send).count();

    auto end_all = std::chrono::high_resolution_clock::now();
    auto total_duration = std::chrono::duration_cast<std::chrono::microseconds>(end_all - start_all).count();

    run_count++;

    if (run_count > 1) {  // 第一次recv是手动启动的，因此第一次舍弃（手动启动客户端之前会有较长时间差）
      timeSum += total_duration;
      timeMax = std::max(timeMax, total_duration);
      timeMin = std::min(timeMin, total_duration);
      timeAvg = timeSum / (run_count - 1);
      if (total_duration > OVER_US) {
        over_count++;
      }

      // [NEW] 统计 recv 时间
      recvSum += recv_duration;
      recvMax = std::max(recvMax, recv_duration);
      recvMin = std::min(recvMin, recv_duration);
      if (recv_duration > OVER_US) {
        recvOverCount++;
      }

      // [NEW] 统计 send 时间
      sendSum += send_duration;
      sendMax = std::max(sendMax, send_duration);
      sendMin = std::min(sendMin, send_duration);
      if (send_duration > OVER_US) {
        sendOverCount++;
      }
      sendAvg = sendSum / (run_count - 1);
      recvAvg = recvSum / (run_count - 1);

      std::ostringstream oss;
      oss << "Round " << run_count << " | Total: " << total_duration << " µs"
          << " | Recv: " << recv_duration << " µs"
          << " | Send: " << send_duration << " µs"
          << " | Max: " << timeMax << " µs"
          << " | Min: " << timeMin << " µs"
          << " | Avg: " << timeAvg << " µs"
          << " | Over " << OVER_US << " µs count: " << over_count << "\n    ↳ RecvMax: " << recvMax
          << " µs, RecvMin: " << recvMin << " µs, RecvAvg: " << recvAvg << " µs, RecvOverCount: " << recvOverCount
          << "\n    ↳ SendMax: " << sendMax << " µs, SendMin: " << sendMin << " µs, SendAvg: " << sendAvg
          << " µs, SendOverCount: " << sendOverCount;

      std::string msg = oss.str();
      SLOG_INFO("%s", msg.c_str());
    }
  }

  if (pServer_r) pServer_r->UnInited();
  if (pServer_w) pServer_w->UnInited();
  delete[] data;
  std::fflush(stdout);

  return 0;
}