/// \brief To create a basic command line program.
#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "ivshm_interface/ivshm_api.h"
#include "ivshm_interface/ivshm_topic_defined.h"
#include "slog/slog.hpp"

namespace {
[[maybe_unused]] std::uint64_t g_times{0};

// 时间转换工具类
class TimeConverter {
 public:
  // 从chrono时间点转换为uint64_t（微秒级时间戳）
  static auto ChronoToUint64(const std::chrono::system_clock::time_point& time_point) -> uint64_t {
    auto duration = time_point.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::microseconds>(duration).count();
  }

  // 从uint64_t（微秒级时间戳）转换为chrono时间点
  static auto Uint64ToChrono(uint64_t timestamp) -> std::chrono::system_clock::time_point {
    return std::chrono::system_clock::time_point(std::chrono::microseconds(timestamp));
  }

  // 将chrono时间点格式化为年月日时分秒微秒字符串
  static auto FormatChronoTime(const std::chrono::system_clock::time_point& time_point) -> std::string {
    constexpr auto kMicroWigth{6};
    // 转换为时间_t（秒级精度）
    const std::time_t time_t_val = std::chrono::system_clock::to_time_t(time_point);

    // 获取微秒部分
    auto microseconds =
        std::chrono::duration_cast<std::chrono::microseconds>(time_point.time_since_epoch() % std::chrono::seconds(1))
            .count();

    // 转换为本地时间
    std::tm* tm_val = std::localtime(&time_t_val);
    if (tm_val == nullptr) {
      return "Invalid time";
    }

    // 格式化输出
    std::stringstream out;
    out << std::put_time(tm_val, "%Y-%m-%d %H:%M:%S") << "." << std::setw(kMicroWigth) << std::setfill('0')
        << microseconds;
    return out.str();
  }

  // 将uint64_t时间戳格式化为年月日时分秒微秒字符串
  static auto FormatUint64Time(uint64_t timestamp) -> std::string {
    auto time_point = Uint64ToChrono(timestamp);
    return FormatChronoTime(time_point);
  }
};

class Statistics {
 public:
  Statistics() = default;

  auto Update(uint64_t value) -> void {
    constexpr auto kMillSeconds{1000};
    static uint64_t counter = 0;
    if (value >= kMillSeconds) {
      overflow_++;
    }
    if (value > max_ || max_ == 0) {
      max_ = value;
    }
    if (value < min_ || min_ == 0) {
      min_ = value;
    }
    sum_ += value;
    avg_ = static_cast<double>(sum_) / static_cast<double>(++counter);
  }

  auto GetMax() const -> uint64_t { return max_; }
  auto GetMin() const -> uint64_t { return min_; }
  auto GetSum() const -> uint64_t { return sum_; }
  auto GetAvg() const -> double { return avg_; }

  auto ShowStats() const -> void {
    std::cout << "echo times [ " << g_times << "], overflow 1ms times [" << overflow_ << "] Max: " << max_
              << "us, Min: " << min_ << "us, Sum: " << sum_ << "us, Avg: " << avg_ << "us\n";
  }

 private:
  uint64_t max_{};
  uint64_t min_{};
  uint64_t sum_{};
  uint64_t overflow_{};
  mutable double avg_{};
};

Statistics recv_stats;

[[maybe_unused]] const auto kExampleTag{"example.server"};
[[maybe_unused]] constexpr auto kRawSize{1024};

[[maybe_unused]] constexpr auto kRecvTimes{100000};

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
  uint64_t client_timestamp = 0;
  uint64_t old_timestamp = 0;
  std::ofstream ofs("jitter_server.csv");
  while (flag) {
    raw_size = 0;
    auto resp = ipc_r->Recv(&raw_size, reinterpret_cast<char*>(&client_timestamp), 1000);  // NOLINT
    if (resp.has_value()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
      SLOG_ERROR("example.service", "[%s] recv error: %d", topic_str.c_str(), resp.value());
      continue;
    }
    if (g_times == 0) {
      old_timestamp = TimeConverter::ChronoToUint64(std::chrono::system_clock::now());
    }
    g_times++;
    auto now_timestamp = TimeConverter::ChronoToUint64(std::chrono::system_clock::now());
    ipc_r->Send(static_cast<size_t>(sizeof(now_timestamp)), reinterpret_cast<char*>(&now_timestamp), timeout);
    recv_stats.Update(now_timestamp - old_timestamp);
    ofs << now_timestamp << ',' << old_timestamp << '\n';
    old_timestamp = now_timestamp;
  }
  ipc_r->UnInited();
  std::cout << "exitxxxxxxxxxxxxxxxxxxxxxxxxxxxx[" << topic_str << "]" << std::endl;
}
}  // namespace

auto main(int argc, char** argv) -> int {  // NOLINT
  constexpr auto kTopicCount = 1;
  std::signal(SIGINT, HandleSignal);
  printf("My Sample Service: Main: Entry\n");
  SLOG_DEFAULT_LEVEL(slog::SlogLevel::INFO);

  auto show_th = std::thread([]() {
    while (flag) {
      std::this_thread::sleep_for(std::chrono::seconds(1));
      recv_stats.ShowStats();
    }
  });

  std::vector<std::thread> threads;
  threads.reserve(kTopicCount);
  for (int i = 0; i < kTopicCount; ++i) {
    threads.emplace_back(ThreadRecv, static_cast<ivshm::topic::Topic>(i), 0, ivshm::RWMode::kRmode);
  }

  for (auto& thread : threads) {
    thread.join();
  }
  show_th.join();

  printf("My Sample Service: Main: Exit\n");
  return 0;
}
