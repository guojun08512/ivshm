/// \brief To create a basic command line program.

#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

#include "ivshm_interface/ivshm_api.h"
#include "ivshm_interface/ivshm_topic_defined.h"

auto main() -> int {
  printf("My Sample Service: Main: Entry\n");
  auto *ipc_r = ivshm::ChanImpl::instance();
  size_t raw_size = 1024;  // NOLINT
  ipc_r->Inited(ivshm::topic::kAegis, raw_size);
  char msg[1024] = {0};  // NOLINT
  memset(msg, 0, raw_size);
  while (true) {
    ipc_r->Sub(&raw_size, msg, 1000);  // NOLINT
    if (raw_size == 1024) {  // NOLINT
      continue;
    }
    printf("==raw_size (%ld)===== %s \n", raw_size, msg);
    break;
  }
  return 0;
}
