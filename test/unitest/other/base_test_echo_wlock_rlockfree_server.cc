#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

#include "ivshm_interface/ivshm_api.h"
#include "ivshm_interface/ivshm_topic_defined.h"

auto main() -> int {
  printf("My Sample Service: Main: Entry\n");
  constexpr auto kDelay{std::chrono::milliseconds(10)};

  auto *ipc_r = ivshm::ChanImpl::instance();
  size_t raw_size = 0;  // NOLINT
  ipc_r->Inited(ivshm::topic::kEagle, raw_size);
  while (true) {
    ipc_r->WLock();
    std::this_thread::sleep_for(kDelay);
    ipc_r->RLockFree();
  }
  printf("My Sample Service: Main: Exit\n");
  return 0;
}