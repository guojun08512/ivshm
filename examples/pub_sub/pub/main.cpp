/// \brief To create a basic command line program.

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <thread>

#include "ivshm_interface/ivshm_api.h"
#include "ivshm_interface/ivshm_topic_defined.h"

auto main() -> int {
  std::cout << "My Sample Client: Entry" << std::endl;
  auto *ipc_w = ivshm::ChanImpl::instance();
  auto timeout = 1000; // NOLINT
  ipc_w->Inited(ivshm::topic::kAegis, 1024); // NOLINT
  char msg[6] = "Copy."; // NOLINT
  if (!ipc_w->Pub(sizeof(msg), static_cast<void *>(msg), timeout)) {
    std::cout << "My Sample Client: message send error" << std::endl;
  } else {
    std::cout << "My Sample Client: message send [Copy]" << std::endl;
  };
  return 0;
}
