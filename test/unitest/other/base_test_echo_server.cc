#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

#include "ivshm_interface/ivshm_api.h"
#include "ivshm_interface/ivshm_topic_defined.h"

auto main() -> int {
  printf("My Sample echo server: Main: Entry\n");
  constexpr auto kMsg{std::string_view{"abcdefghijklmnopqrstuvwxyz._0123456789"}};
  constexpr auto kTimeout{1000};
  SLOG_DEFAULT_LEVEL(slog::SlogLevel::WARN);

  auto *ipc_r = ivshm::ChanImpl::instance();
  size_t raw_size = 0;  // NOLINT
  ipc_r->Inited(ivshm::topic::kAegis, raw_size);
  while (true) {
    ipc_r->WLock();
    char msg[1024] = {0};  // NOLINT
    memset(msg, 0, raw_size);
    auto status = ipc_r->Recv(&raw_size, msg, kTimeout);
    if (!status) {
      std::cout << "ivshm send failed\n";
      continue;
    }
    status = ipc_r->Send(raw_size, msg, kTimeout);
    ipc_r->RLockFree();
  }
  printf("My echo server: Main: Exit\n");
  return 0;
}