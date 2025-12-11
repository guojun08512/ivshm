#include <chrono>
#include <slog/slog.hpp>
#include <thread>

#include "ivshm_lockfile.h"

auto main() -> int {
  constexpr auto kSleepSeconds{5};
  SLOG_DEFAULT_LEVEL(slog::SlogLevel::INFO);
  constexpr auto kPath = "test_lockfile";
  auto lockfile = ivshm::LockFile(kPath);

  auto status = lockfile.Lock();
  if (status) {
    SLOG_INFO("test.lockfile", "%s file lock success", kPath);
  } else {
    SLOG_ERROR("test.lockfile", "%s file lock failed", kPath);
    return -1;
  }

  std::this_thread::sleep_for(std::chrono::seconds(kSleepSeconds));
  status = lockfile.Unlock();
  return 0;
}