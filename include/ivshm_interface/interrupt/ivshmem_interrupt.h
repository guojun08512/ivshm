#ifndef SHM_INTERRUPT_H_
#define SHM_INTERRUPT_H_

#include <cstdint>
#include <memory>
#include <vector>

#include "ivshm_interface/common/export.h"
#include "ivshm_interface/memory/share_memory.h"

#if defined(IPC_OS_WINDOWS_)
#include "ivshm_platform/win/interrupt/ivshmem_interrupt.h"
#elif defined(IPC_OS_LINUX)
#include "ivshm_platform/linux/interrupt/ivshmem_interrupt.h"
#else /*IPC_OS*/
#error "Unsupported platform."
#endif

namespace ivshm::sync {
class IPC_EXPORT Interrupt {
 private:
  std::shared_ptr<ivshm::detail::sync::Interrupt> pmtx_;
  Interrupt(Interrupt const &) = delete;                      // NOLINT
  auto operator=(Interrupt const &) -> Interrupt & = delete;  // NOLINT

 public:
  Interrupt() {
    if (pmtx_ == nullptr) {
      pmtx_ = std::make_shared<ivshm::detail::sync::Interrupt>();
    }
  }
  ~Interrupt();
  auto Init(char const *topic) -> bool;
  auto OurPeerID() -> int64_t;
  auto Notify(int64_t peer_id, int64_t vetor_id) -> bool;
  auto Block(int64_t vetor_id, std::int64_t timeout) -> bool;
  auto GetPeerIDs() -> std::vector<int64_t>;
  auto SetHandle(std::shared_ptr<ivshm::shm::Handle> &handle) -> void;
};
}  // namespace ivshm::sync
#endif  // SHM_INTERRUPT_H_
