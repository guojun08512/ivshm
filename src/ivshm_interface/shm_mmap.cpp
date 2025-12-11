#include <array>
#include <cstddef>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "ivshm_interface/shm_mmap/mmap.h"

// NOLINTBEGIN
namespace ivshm {
namespace shm {

class Handle::Handle_ {
 public:
  std::shared_ptr<shm::IdInfoT> id_;
};

Handle::Handle() { p_ = std::make_shared<Handle_>(); }

Handle::Handle(std::string topic, std::size_t size, unsigned mode) : Handle() { Acquire(topic, size, mode); }

Handle::Handle(Handle&& rhs) noexcept : p_(rhs.p_) {}

Handle::~Handle() { Release(); }

void Handle::Swap(Handle& rhs) noexcept { std::swap(p_, rhs.p_); }

auto Handle::operator=(Handle rhs) noexcept -> Handle& {
  Swap(rhs);
  return *this;
}

auto Handle::Valid() const noexcept -> bool { return p_->id_ != nullptr && p_->id_->mem_ != nullptr; }

auto Handle::Size() const noexcept -> std::size_t { return p_->id_->size_; }

auto Handle::Pid() const noexcept -> std::shared_ptr<shm::IdInfoT>& { return p_->id_; }

auto Handle::Name() const noexcept -> char const* { return p_->id_->name_.c_str(); }

// auto Handle::Ref() const noexcept -> std::int32_t { return shm::GetRef(p_->id_); }

// void Handle::SubRef() noexcept { shm::SubRef(p_->id_); }

auto Handle::Acquire(std::string topic, std::size_t size, unsigned mode) -> bool {
  if (size == 0) {
    SLOG_ERROR("ivshmem.shm_ipc", "fail acquire: size is 0");
    return false;
  }
  auto info = shm::Acquire(topic, size, mode);
  if (info == nullptr) {
    SLOG_ERROR("ivshmem.shm_ipc", "fail acquire: info is nullptr");
    return false;
  }
  p_->id_ = info;
  return Valid();
}

auto Handle::Release() -> std::int32_t {
  if (p_->id_ == nullptr) return -1;
  auto index = shm::Release(p_->id_);
  Detach();
  return index;
}

auto Handle::Get() const -> void* { return p_->id_ ? p_->id_->mem_ : nullptr; }

void Handle::Attach(std::shared_ptr<shm::IdInfoT>& info) {
  if (info == nullptr) return;
  Release();
  p_->id_ = info;
}

auto Handle::Detach() -> void {
  p_->id_ = nullptr;
}
auto Handle::Notify(int peer_id, int vector_id) -> bool { return shm::Notify(p_->id_, peer_id, vector_id); }
auto Handle::Block(int vector_id, std::int64_t timeout) -> bool { return shm::Block(p_->id_, vector_id, timeout); }

auto Handle::OurPeerID() -> int64_t { return shm::OurPeerID(p_->id_); }
auto Handle::GetPeerIDs() -> std::vector<int64_t> {
  auto hdr = reinterpret_cast<ShmHeader*>(p_->id_->mem_);
  if (hdr != nullptr) {
    std::vector<int64_t> ret;
    std::array<int64_t, kMaxPeerLength> arr = {-1};
    memcpy(arr.data(), hdr->host_peer_ids_, hdr->host_count_ * sizeof(int64_t));
    for (size_t i = 0; i < kMaxPeerLength; i++) {
      if (arr.at(i) > 0) {
        ret.push_back(arr.at(i));
      }
    }
    return ret;
  }
  return {};
}
}  // namespace shm
}  // namespace ivshm
// NOLINTEND
