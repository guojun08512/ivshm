#define NOMINMAX
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <sstream>
#include <thread>

#include "ivshm_interface/ivshm_api.h"
#include "ivshm_interface/ivshm_topic_defined.h"
#include "slog/slog.hpp"

const int timeout = 50000;  // 超时时间，单位毫秒

// 全局统计变量
unsigned int run_count = 0;
unsigned int over_count = 0;
unsigned int sendOverCount = 0;
unsigned int recvOverCount = 0;

// 总耗时统计
std::chrono::microseconds::rep totalTimeMax = 0;
std::chrono::microseconds::rep totalTimeMin = std::numeric_limits<std::chrono::microseconds::rep>::max();
std::chrono::microseconds::rep totalTimeSum = 0;
std::chrono::microseconds::rep totalTimeAvg = 0;

// Send 耗时统计
std::chrono::microseconds::rep sendTimeMax = 0;
std::chrono::microseconds::rep sendTimeMin = std::numeric_limits<std::chrono::microseconds::rep>::max();
std::chrono::microseconds::rep sendTimeSum = 0;
std::chrono::microseconds::rep sendTimeAvg = 0;

// Recv 耗时统计
std::chrono::microseconds::rep recvTimeMax = 0;
std::chrono::microseconds::rep recvTimeMin = std::numeric_limits<std::chrono::microseconds::rep>::max();
std::chrono::microseconds::rep recvTimeSum = 0;
std::chrono::microseconds::rep recvTimeAvg = 0;

// 开辟空间默认直接指定为32M
const size_t IVSHM_MEM_SIZE = 32 * 1024 * 1024;
const auto kExampleTag{"example.client"};

int main(int argc, char* argv[]) {
  SLOG_DEFAULT_LEVEL(slog::SlogLevel::INFO);
  std::shared_ptr<ivshm::ChanImpl> pClient_w = nullptr;
  std::shared_ptr<ivshm::ChanImpl> pClient_r = nullptr;
  unsigned int BUFFER_SIZE = 0;
  unsigned int EXECUTION_COUNT = 0;
  unsigned int OVER_US = 0;

  if (argc < 4) {
    std::cerr << "Usage: " << argv[0] << " <buffer_size_in_bytes> <repeat_count> <threshold_in_microseconds>\n";
    return 1;
  }

  BUFFER_SIZE = std::atoi(argv[1]);
  EXECUTION_COUNT = std::atoi(argv[2]);
  OVER_US = std::atoi(argv[3]);

  if (BUFFER_SIZE == 0 || BUFFER_SIZE > 30 * 1024 * 1024) {
    std::cerr << "Invalid buffer size.\n";
    return 1;
  }
  if (EXECUTION_COUNT == 0 || EXECUTION_COUNT > 50000) {
    std::cerr << "Invalid execution count.\n";
    return 1;
  }
  if (OVER_US == 0) {
    std::cerr << "Invalid threshold time.\n";
    return 1;
  }

  uint8_t* data = new uint8_t[BUFFER_SIZE];
  std::memset(data, 0, BUFFER_SIZE);
  size_t raw_size = 0;

  // 该通道用于客户端写
  pClient_w = ivshm::ChannelMgr::instance()->GetChannel(ivshm::topic::kAegis, IVSHM_MEM_SIZE, ivshm::kWmode);
  if (!pClient_w) {
    SLOG_ERROR(kExampleTag, "Failed to get channel from ChannelMgr");
    return -1;
  }

  // 该通道用于客户端读
  pClient_r = ivshm::ChannelMgr::instance()->GetChannel(ivshm::topic::kEagle, IVSHM_MEM_SIZE, ivshm::kWmode);
  if (!pClient_r) {
    SLOG_ERROR(kExampleTag, "Failed to get channel from ChannelMgr");
    return -1;
  }

  while (run_count < EXECUTION_COUNT) {
    raw_size = 0;

    auto total_start = std::chrono::high_resolution_clock::now();

    auto send_start = std::chrono::high_resolution_clock::now();
    [[maybe_unused]] auto wRsp = pClient_w->Send(BUFFER_SIZE, data, timeout).value_or(ivshm::ErrCode::kSuccess);
    auto send_end = std::chrono::high_resolution_clock::now();

    auto recv_start = std::chrono::high_resolution_clock::now();
    [[maybe_unused]] auto rRsp = pClient_r->Recv(&raw_size, data, timeout);
    auto recv_end = std::chrono::high_resolution_clock::now();

    if (rRsp.has_value()) {
      std::this_thread::sleep_for(std::chrono::microseconds(1));
      continue;
    }

    auto total_end = std::chrono::high_resolution_clock::now();

    auto send_duration = std::chrono::duration_cast<std::chrono::microseconds>(send_end - send_start).count();
    auto recv_duration = std::chrono::duration_cast<std::chrono::microseconds>(recv_end - recv_start).count();
    auto total_duration = std::chrono::duration_cast<std::chrono::microseconds>(total_end - total_start).count();

    run_count++;

    // 更新统计信息
    totalTimeSum += total_duration;
    sendTimeSum += send_duration;
    recvTimeSum += recv_duration;

    totalTimeMax = std::max(totalTimeMax, total_duration);
    totalTimeMin = std::min(totalTimeMin, total_duration);
    sendTimeMax = std::max(sendTimeMax, send_duration);
    sendTimeMin = std::min(sendTimeMin, send_duration);
    recvTimeMax = std::max(recvTimeMax, recv_duration);
    recvTimeMin = std::min(recvTimeMin, recv_duration);

    if (total_duration > OVER_US) over_count++;
    if (send_duration > OVER_US) sendOverCount++;
    if (recv_duration > OVER_US) recvOverCount++;

    totalTimeAvg = totalTimeSum / run_count;
    sendTimeAvg = sendTimeSum / run_count;
    recvTimeAvg = recvTimeSum / run_count;

    // 格式统一日志输出（单位为 us）
    std::ostringstream oss;
    oss << "Round " << run_count << " | Total: " << total_duration << " us"
        << " | Send: " << send_duration << " us"
        << " | Recv: " << recv_duration << " us"
        << " | Max: " << totalTimeMax << " us"
        << " | Min: " << totalTimeMin << " us"
        << " | Avg: " << totalTimeAvg << " us"
        << " | Over " << OVER_US << " us count: " << over_count << "\n    ↳ SendMax: " << sendTimeMax
        << " us, SendMin: " << sendTimeMin << " us, SendAvg: " << sendTimeAvg << " us, SendOverCount: " << sendOverCount
        << "\n    ↳ RecvMax: " << recvTimeMax << " us, RecvMin: " << recvTimeMin << " us, RecvAvg: " << recvTimeAvg
        << " us, RecvOverCount: " << recvOverCount;

    SLOG_INFO("%s", oss.str().c_str());
  }

  // 最终统计结果
  std::cout << "[FINAL] Total Max: " << totalTimeMax << " us, Min: " << totalTimeMin << " us, Avg: " << totalTimeAvg
            << " us\n"
            << "[FINAL] Send  Max: " << sendTimeMax << " us, Min: " << sendTimeMin << " us, Avg: " << sendTimeAvg
            << " us, OverCount: " << sendOverCount << "\n"
            << "[FINAL] Recv  Max: " << recvTimeMax << " us, Min: " << recvTimeMin << " us, Avg: " << recvTimeAvg
            << " us, OverCount: " << recvOverCount << "\n"
            << "[FINAL] Over " << OVER_US << " us Count: " << over_count << std::endl;

  // 清理资源
  pClient_w->UnInited();
  pClient_r->UnInited();
  delete[] data;
  std::fflush(stdout);

  std::this_thread::sleep_for(std::chrono::seconds(3));
  return 0;
}
