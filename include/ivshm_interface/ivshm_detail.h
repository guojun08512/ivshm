
#ifndef IVSHM_SERVER_DETAIL
#define IVSHM_SERVER_DETAIL

#include <chrono>
#include <cstdint>
#include <future>
#include <memory>
#include <optional>
#include <unordered_map>

#include "ivshm_interface/common/macros.h"
#include "ivshm_interface/interrupt/ivshmem_interrupt.h"
#include "ivshm_interface/ivshm_topic_defined.h"
#include "ivshm_interface/memory/share_memory.h"
#include "slog/slog.hpp"

namespace ivshm {

enum class InterruptVectorId {
  kDefault = 0,
};

class DetailImpl {
 public:
  DetailImpl(topic::Topic topic_id, size_t cap, RWMode mode) {
    if (cap < kTotalMemory) {
      cap = kTotalMemory;
    }
    auto topic = topic::EnumToString(topic_id);
    if (!interrupt_.Init(topic.c_str())) {
      SLOG_ERROR("ivshmem.shm_ipc", "DetailImpl Construct Socket Created Failed");
      return;
    }
    que_ = std::make_shared<ShmRingBuffer>(topic.c_str(), cap, mode);
    if (que_->GetShmHeader() == nullptr) {
      return;
    }
    if (!que_->GetShmHeader()->HasRecv()) {
      memset(que_->GetShmHeader()->topic_.data(), 0, que_->GetShmHeader()->topic_.size());
      que_.reset();
      return;
    }
    interrupt_.SetHandle(que_->GetShmHandle());
    auto peer_ids = interrupt_.GetPeerIDs();
    for (auto peer_id : peer_ids) {
      SLOG_DEBUG("ivshmem.shm_ipc", "peer_id == %ld", peer_id);
    }
    if (!peer_ids.empty()) que_->SetHosts(peer_ids.data(), peer_ids.size());
    topic_id_ = topic_id;
  }
  auto GetQueInfo() -> std::shared_ptr<ShmRingBuffer> { return que_; }

  auto Send(std::size_t size, void* data, std::int64_t timeout) -> std::optional<ErrCode> {
    if (data == nullptr || size == 0) {
      return std::make_optional(kIvaliedDataSize);
    }
    if (que_ == nullptr) {
      return std::make_optional(kQueuePrepareFailed);
    }
    auto task = [&]() -> std::optional<ErrCode> {
      auto ret = que_->PushBack(data, size, timeout);
      if (ret != kSuccess) {
        return std::make_optional(ret);
      }
      return std::nullopt;
    };
    auto ret = task();
    if (ret.has_value()) {
      return ret;
    }
    Resume();
    return std::nullopt;
  }

  auto Recv(size_t* size, void* data, std::int64_t timeout) -> std::optional<ErrCode> {
    if (que_ == nullptr) {
      return std::make_optional(kQueuePrepareFailed);
    }
    auto ret = Suspend(timeout);
    if (!ret) {
      return std::make_optional(kWaitForRingbufferEventFailed);
    }
    auto task = [&]() -> std::optional<ErrCode> {
      auto status = que_->Pop(data, size, timeout);
      if (status != kSuccess) {
        return std::make_optional(status);
      }
      return std::nullopt;
    };
    auto task_ret = task();
    if (task_ret.has_value()) {
      return task_ret;
    }
    return std::nullopt;
  }

 private:
  auto Suspend(std::int64_t timeout) -> bool {
    if (que_ == nullptr) {
      return false;
    }
    return interrupt_.Block(static_cast<int>(InterruptVectorId::kDefault), timeout);
  }

  auto Resume() -> bool {
    if (que_ == nullptr) {
      return false;
    }
    bool ret = false;
    for (auto peer_id : interrupt_.GetPeerIDs()) {
      if (peer_id == interrupt_.OurPeerID()) {
        continue;
      }
      ret = interrupt_.Notify(peer_id, static_cast<int>(InterruptVectorId::kDefault));
    }
    return ret;
  }

  topic::Topic topic_id_;
  sync::Interrupt interrupt_;
  std::shared_ptr<ShmRingBuffer> que_;
  DISALLOW_COPY_AND_ASSIGN(DetailImpl)  // NOLINT
};

}  // namespace ivshm

#endif  // IVSHM_SERVER_DETAIL