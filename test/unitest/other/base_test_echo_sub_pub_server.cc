/// \brief To create a basic command line program.

#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

#include "ivshm_interface/ivshm_api.h"
#include "ivshm_interface/ivshm_topic_defined.h"

auto main() -> int {
  std::cout << "My Sample echo sub pub server : Main: Entry\n";
  constexpr auto kDelay{std::chrono::milliseconds(10)};
  constexpr auto kTimeout{1000};

  auto *ipc_r = ivshm::ChanImpl::instance();
  size_t raw_size = 1024;  // NOLINT
  ipc_r->Inited(ivshm::topic::kHera, raw_size);

  while (true) {
    char msg[1024] = {0};  // NOLINT
    memset(msg, 0, raw_size);
    [[maybe_unused]] auto status = ipc_r->Sub(&raw_size, msg, -1);  // NOLINT
    if (!ipc_r->Pub(raw_size, static_cast<void *>(msg), kTimeout)) {
      std::cout << "My Sample Client: message send error\n";
    } else {
      std::cout << "My Sample Client: message send [Copy]\n";
    };
  }

  return 0;
}
