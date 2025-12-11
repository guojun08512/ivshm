#include "ivshm_interface/interrupt/ivshmem_interrupt.h"
namespace ivshm::sync {

Interrupt::~Interrupt() = default;
auto Interrupt::Init(const char* topic) -> bool { return pmtx_->Init(topic); }
auto Interrupt::Notify(int64_t peer_id, int64_t vetor_id) -> bool { return pmtx_->Notify(peer_id, vetor_id); }
auto Interrupt::Block(int64_t vetor_id, std::int64_t timeout) -> bool { return pmtx_->Block(vetor_id, timeout); }
auto Interrupt::OurPeerID() -> int64_t { return pmtx_->OurPeerID(); }
auto Interrupt::GetPeerIDs() -> std::vector<int64_t> { return pmtx_->GetPeerIDs(); }
auto Interrupt::SetHandle(std::shared_ptr<ivshm::shm::Handle>& handle) -> void {
  return pmtx_->SetHandle(handle);
}
}  // namespace ivshm::sync
