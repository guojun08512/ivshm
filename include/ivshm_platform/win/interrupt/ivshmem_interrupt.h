#ifndef IVSHM_PLATFORM_WIN_INTERRUPT_IVSHMEM_INTERRUPT_H_
#define IVSHM_PLATFORM_WIN_INTERRUPT_IVSHMEM_INTERRUPT_H_

#include <Windows.h>

#include <cstdint>
#include <vector>
#include <memory>
#include "ivshm_platform/win/publish.h"
#include "memory/share_memory.h"
#include "shm_mmap/mmap.h"
#include "slog/slog.hpp"

namespace ivshm {
namespace detail {
namespace sync {
class Interrupt {
  std::shared_ptr<shm::Handle> handle_;

 public:
  auto Init(char const* topic) -> bool { return true; }

  auto Block(int64_t vector_id, std::uint64_t timeout) -> bool { return handle_->Block(vector_id, timeout); }
  auto Notify(int64_t peer_id, int64_t vector_id) -> bool { return handle_->Notify(peer_id, vector_id); }
  auto OurPeerID() -> int64_t { return handle_->OurPeerID(); }
  auto GetPeerIDs() -> std::vector<int64_t> { return handle_->GetPeerIDs(); }
  auto SetHandle(const std::shared_ptr<ivshm::shm::Handle>& handle) -> void { handle_ = handle; }
};
}  // namespace sync
}  // namespace detail
}  // namespace ivshm
#endif  // IVSHM_PLATFORM_WIN_INTERRUPT_IVSHMEM_INTERRUPT_H_
