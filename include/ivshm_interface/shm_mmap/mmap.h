#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iostream>
#include <memory>
#include <ostream>
#include <slog/slog.hpp>
#include <string>
#include <utility>

#include "ivshm_interface/common/export.h"
#include "ivshm_platform/detail.h"

namespace ivshm::shm {

const int kMaxPeerLength = 256;

using ShmHeader = struct ShmHeader {
  [[nodiscard]] auto HasRecv() const -> bool { return has_recv_ > 0; }
  auto AddRecv() -> void { has_recv_ = 1; }
  auto DelRecv() -> void { has_recv_ = 0; }

  std::array<char, 20> topic_;             // NOLINT
  int64_t host_peer_ids_[kMaxPeerLength];  // NOLINT
  size_t host_count_;                      // NOLINT
  size_t total_size_;                      // max number of logs
  uint16_t has_recv_{static_cast<uint16_t>(0)};
  std::atomic<std::uint64_t> w_ptr;
  std::atomic<std::uint64_t> r_ptr;
};
#if defined(IPC_OS_WINDOWS_)
#include <windows.h>

#include "ivshm_platform/win/publish.h"
struct IdInfoT {
  HANDLE handle;
  IVSHMEM_PEERID peer_id_;
  std::vector<IVSHMEM_EVENT> events;
  void* mem_ = nullptr;
  std::size_t size_ = 0;
  std::string name_;
  IdInfoT(HANDLE handle, void* mem, std::size_t size, const std::string& name,
          const std::vector<IVSHMEM_EVENT>& eventList, IVSHMEM_PEERID peer_id)
      : handle(handle), mem_(mem), size_(size), name_(name), events(eventList), peer_id_(peer_id) {}
};
#elif defined(IPC_OS_LINUX)
struct IdInfoT {
  int sfd_ = -1;
  uint32_t* doorbell_ptr_{nullptr};
  void* mem_ = nullptr;
  std::size_t size_ = 0;
  std::string name_;
  IdInfoT(int sfd, void* mem, std::size_t size, std::string name)
      : sfd_(sfd), mem_(mem), size_(size), name_(std::move(name)) {}
};
#endif

enum : unsigned { kCreate = 0x01, kOpen = 0x02 };

IPC_EXPORT auto Acquire(std::string topic, std::size_t size, unsigned mode = kCreate | kOpen)
    -> std::shared_ptr<IdInfoT>;
IPC_EXPORT auto Release(const std::shared_ptr<IdInfoT>& info) -> std::int32_t;
IPC_EXPORT void Remove(const std::shared_ptr<IdInfoT>& info);
IPC_EXPORT void Remove(char const* topic);

// IPC_EXPORT auto GetRef(const std::shared_ptr<IdInfoT>& info) -> std::int32_t;
// IPC_EXPORT void SubRef(const std::shared_ptr<IdInfoT>& info);
IPC_EXPORT auto Notify(const std::shared_ptr<IdInfoT>& info, int peer_id, int vector_id) -> bool;
IPC_EXPORT auto Block(const std::shared_ptr<IdInfoT>& info, int vetor_id, std::int64_t timeout) -> bool;
IPC_EXPORT auto OurPeerID(const std::shared_ptr<IdInfoT>& info) -> int64_t;
class IPC_EXPORT Handle {
 public:
  Handle();
  Handle(std::string topic, std::size_t size, unsigned mode = kCreate | kOpen);
  Handle(Handle&& rhs) noexcept;

  ~Handle();

  void Swap(Handle& rhs) noexcept;
  auto operator=(Handle rhs) noexcept -> Handle&;

  [[nodiscard]] auto Valid() const noexcept -> bool;
  [[nodiscard]] auto Size() const noexcept -> std::size_t;
  [[nodiscard]] auto Name() const noexcept -> char const*;
  [[nodiscard]] auto Pid() const noexcept -> std::shared_ptr<shm::IdInfoT>&;
  // [[nodiscard]] auto Ref() const noexcept -> std::int32_t;
  // void SubRef() noexcept;

  auto Acquire(std::string topic, std::size_t size, unsigned mode = kCreate | kOpen) -> bool;
  auto Release() -> std::int32_t;

  [[nodiscard]] auto Get() const -> void*;

  void Attach(std::shared_ptr<IdInfoT>& info);
  void Detach();

  auto Notify(int peer_id, int vector_id) -> bool;
  auto Block(int vector_id, std::int64_t timeout) -> bool;
  auto OurPeerID() -> int64_t;
  auto GetPeerIDs() -> std::vector<int64_t>;

 private:
  class Handle_;
  std::shared_ptr<Handle_> p_;
  std::vector<int64_t> peer_ids_;
  // Handle_* p_;
};

}  // namespace ivshm::shm
