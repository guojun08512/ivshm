
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <atomic>
#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <unordered_map>
#include <utility>

#include "ivshm_interface/ivshm_topic_defined.h"
#include "ivshm_interface/shm_mmap/mmap.h"
#include "ivshm_platform/linux/interrupt/ivshmem_interrupt.h"
#include "slog/slog.hpp"

namespace ivshm::shm {

auto GetMemGuest(const std::shared_ptr<IdInfoT>& info, std::size_t* size) -> void;

auto Acquire(std::string topic, std::size_t size, unsigned mode) -> std::shared_ptr<IdInfoT> {  // NOLINT
  if (topic.empty()) return nullptr;
  // match GUEST
  if (!ivshm::detail::sync::IsHost()) {
    constexpr auto kFlag = O_RDWR;
    constexpr auto kMode = S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH;

    auto k_topic = ivshm::topic::kVirtualMachineDeviceTopic.find(topic);
    if (k_topic == ivshm::topic::kVirtualMachineDeviceTopic.end()) {
      SLOG_ERROR("ivshmem.shm_ipc", "fail topics[%s] not found", k_topic->second.c_str());
      return nullptr;
    }

    auto ivpci_fd = ::open(k_topic->second.c_str(), kFlag, kMode);
    if (ivpci_fd == -1) {
      SLOG_ERROR("ivshmem.shm_ipc", "fail open ivpci device [%d]: %s, topic : [%s]", errno,
                 k_topic->second.c_str(), topic.c_str());
      return nullptr;
    }
    auto info = std::make_shared<IdInfoT>(ivpci_fd, nullptr, size, topic);
    GetMemGuest(info, &size);
    return info;
  }

  // match HOST
  // Open the object for read-write access.
  int flag = O_RDWR;
  int sfd = ::shm_open(topic.c_str(), flag, S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH);
  if (sfd == -1) {
    SLOG_ERROR("ivshmem.shm_ipc", "fail shm_open[%d]: %s", errno, topic.c_str());
    return nullptr;
  }
  auto info = std::make_shared<IdInfoT>(sfd, nullptr, size, topic);
  info->mem_ = ::mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, sfd, 0);
  if (info->mem_ == MAP_FAILED) {
    SLOG_ERROR("ivshmem.shm_ipc", "fail mmap[%d]: %s, size = %zd", errno, info->name_.c_str(), size);
    return nullptr;
  }
  ::close(info->sfd_);
  info->sfd_ = -1;
  return info;
}

auto GetMemGuest(const std::shared_ptr<IdInfoT>& info, std::size_t* size) -> void {
  auto* mem = static_cast<void*>(::mmap(nullptr, *size, PROT_READ | PROT_WRITE, MAP_SHARED, info->sfd_, 0));
  if (mem == MAP_FAILED) {
    SLOG_ERROR("ivshmem.shm_ipc", "fail mmap[%d]: %s, size = %zd", errno, info->name_.c_str(), info->size_);
    return;
  }

  ::close(info->sfd_);
  info->sfd_ = -1;
  info->mem_ = mem;
  if (size != nullptr) {
    *size = info->size_;
  }
}

auto Release(const std::shared_ptr<IdInfoT>& info) -> std::int32_t {
  if (info == nullptr) {
    SLOG_ERROR("ivshmem.shm_ipc", "fail release: invalid sid (null)");
    return -1;
  }
  std::int32_t ret = -1;

  if (!ivshm::detail::sync::IsHost()) {
    if (info->mem_ != nullptr && info->size_ > 0) {
      ::munmap(info->mem_, info->size_);
      if (ret <= 1) {
        if (!info->name_.empty()) {
          ::close(info->sfd_);
        }
      }
    } else {
      SLOG_ERROR("ivshmem.shm_ipc", "fail release: invalid sid (mem = %p, size = %zd), name = %s", info->mem_,
                 info->size_, info->name_.c_str());
    }
    return ret;
  }

  if (info->mem_ != nullptr && info->size_ > 0) {
    ::munmap(info->mem_, info->size_);
  } else {
    SLOG_ERROR("ivshmem.shm_ipc", "fail release: invalid sid (mem = %p, size = %zd), name = %s", info->mem_,
               info->size_, info->name_.c_str());
  }
  return ret;
}

void Remove(const std::shared_ptr<IdInfoT>& info) {
  if (info == nullptr) {
    SLOG_ERROR("ivshmem.shm_ipc", "fail remove: invalid sid (null)");
    return;
  }
  auto name = std::move(info->name_);
  Release(info);
}

void Remove(char const* /*topic*/) {
  if (!ivshm::detail::sync::IsHost()) {
    return;
  }
}

void Remove(int sfd) {
  if (!ivshm::detail::sync::IsHost()) {
    ::close(sfd);
  }
}

auto Notify(const std::shared_ptr<IdInfoT>& info, int peer_id, int vector_id) -> bool {
  if (!info) {
    SLOG_ERROR("ivshmem.shm_ipc", "args \"info\" is nullptr");
    return false;
  }
  if (!ivshm::detail::sync::IsHost()) {
    constexpr auto kPeerIDMask{16};
    // auto iter = ivshm::topic::kVirtualMachineDeviceTopic.find(info->name_);
    auto value = (((peer_id)&std::numeric_limits<uint16_t>::max()) << kPeerIDMask) +
                 (vector_id & std::numeric_limits<uint16_t>::max());
    auto ret = ::write(info->sfd_, &value, sizeof(value));
    if (ret <= 0) {
      SLOG_ERROR("ivshmem.interrupt", "fail write vector event [%d]: %s", errno,
                 topic::kVirtualMachineDeviceTopic.find(info->name_)->second.c_str());
      return false;
    }
    SLOG_DEBUG("ivshmem.interrupt", "notify [%lld][%lld]", peer_id, vector_id);
  }

  return true;
}

auto Block(const std::shared_ptr<IdInfoT>& info, [[maybe_unused]] int vetor_id, std::int64_t /*timeout*/) -> bool {
  if (!info) {
    SLOG_ERROR("ivshmem.shm_ipc", "args \"info\" is nullptr");
    return false;
  }

  if (!ivshm::detail::sync::IsHost()) {
    int event{0};
    SLOG_ERROR("ivshmem.shm_ipc", "fail read vector event [%d]: %s, size = %zd", errno, info->name_.c_str(),
               info->size_);
    auto ret = ::read(info->sfd_, &event, sizeof(event));
    if (ret <= 0) {
      SLOG_ERROR("ivshmem.shm_ipc", "fail read vector event [%d]: %s, size = %zd", errno, info->name_.c_str(),
                 info->size_);
      return false;
    }
  }

  return true;
}

auto OurPeerID(const std::shared_ptr<IdInfoT>& info) -> int64_t {
  if (!info) {
    SLOG_ERROR("ivshmem.shm_ipc", "args \"info\" is nullptr");
    return -1;
  }

  if (!ivshm::detail::sync::IsHost()) {
    [[maybe_unused]] auto ret = ioctl(info->sfd_, IOCTL_IVPOSITION, &info->sfd_);
    if (ret < 0) {
      SLOG_ERROR("ivshmem.shm_ipc", "fail ioctl[%d]: %s, size = %zd", errno, info->name_.c_str(), info->size_);
      return -1;
    }
  }

  return 0;
}

}  // namespace ivshm::shm
