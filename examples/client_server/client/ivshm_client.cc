#include <chrono>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <sstream>
#include <thread>

#include "ivshm_interface/ivshm_api.h"
#include "ivshm_interface/ivshm_topic_defined.h"
#include "slog/slog.hpp"

namespace {

std::uint64_t send_times{0};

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
    std::cout << "echo times [ " << send_times << "], overflow 1ms times [" << overflow_ << "] Max: " << max_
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

[[maybe_unused]] const auto kExampleTag{"example.client"};
[[maybe_unused]] constexpr auto kRawSize{1024};
[[maybe_unused]] constexpr auto kSendTimes{100000};

[[maybe_unused]] std::mutex g_mutex;
[[maybe_unused]] std::condition_variable g_cond;
bool flag = true;
const int timeout = 1000 * 1000;  // NOLINT
const int kRetryCount = 3;
[[maybe_unused]] char msg[1024] = {0};  // NOLINT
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
  auto resp = ivshm::ErrCode::kSuccess;
  size_t raw_size = 0;
  uint64_t server_timestamp = 0;
  std::ofstream ofs("jitter_client.csv");
  while (flag) {
    try {
      auto now_timestamp = TimeConverter::ChronoToUint64(std::chrono::system_clock::now());
      resp = ipc_w->Send(static_cast<size_t>(sizeof(now_timestamp)), reinterpret_cast<char*>(&now_timestamp), timeout)
                 .value_or(ivshm::ErrCode::kSuccess);  // NOLINT

      if (resp != ivshm::ErrCode::kSuccess) {
        std::cout << "ErrorCode: " << resp << std::endl;
        exit(-1);
      }
      send_times++;
      for (int j = 0; j < kRetryCount; j++) {
        resp = ipc_w->Recv(&raw_size, reinterpret_cast<char*>(&server_timestamp), timeout)
                   .value_or(ivshm::ErrCode::kSuccess);  // NOLINT
        if (resp != ivshm::ErrCode::kSuccess) {
          std::this_thread::sleep_for(std::chrono::milliseconds(1));
          SLOG_INFO(kExampleTag, "XXXXXXXXXXXXXXXXX[%s] retry %d, resp = %d, times = %d",
                    ivshm::topic::EnumToString(topic_id).c_str(), j, resp, send_times);
          continue;
        }
        auto cur_timestamp = TimeConverter::ChronoToUint64(std::chrono::system_clock::now());
        ofs << cur_timestamp << ',' << now_timestamp << '\n';
        recv_stats.Update(cur_timestamp - now_timestamp);
        break;
      }
      raw_size = 0;
    } catch (std::exception& e) {
      std::cout << e.what() << std::endl;
    }
  }
}
}  // namespace

auto main() -> int {  // NOLINT
  std::signal(SIGINT, HandleSignal);
  constexpr auto kTopicCount = 1;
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
    threads.emplace_back(ThreadSend, static_cast<ivshm::topic::Topic>(i), 0, ivshm::RWMode::kWmode);
  }

  for (auto& thread : threads) {
    thread.join();
  }

  show_th.join();

  std::cout << "My Sample Client: Exit" << std::endl;
  return 0;
}
