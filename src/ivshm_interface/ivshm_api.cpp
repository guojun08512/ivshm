#include "ivshm_interface/ivshm_api.h"

#include <array>
#include <memory>
#include <utility>

#include "ivshm_interface/ivshm_detail.h"
#include "ivshm_interface/ivshm_lockfile.h"
#include "ivshm_interface/ivshm_topic_defined.h"
#include "ivshm_interface/shm_mmap/mmap.h"
#include "ivshm_platform/detail.h"

namespace ivshm {

ChanImpl::ChanImpl() = default;

auto ChanImpl::Inited(topic::Topic topic_id, size_t cap, RWMode mode) -> bool {
  lockfile_ = std::make_shared<LockFile>(topic::EnumToString(topic_id));
  if (lockfile_ == nullptr) {
    SLOG_ERROR("ivshmem.shm_ipc", "\"%s\" lockfile create failed", lockfile_->Path().data());
    return false;
  }
  is_locked_ = lockfile_->Lock();
  if (!is_locked_) {
    SLOG_ERROR("ivshmem.shm_ipc", "file \"%s\" lock failed", lockfile_->Path().data());
    return false;
  }
  detail_ = std::make_shared<DetailImpl>(topic_id, cap, mode);
  mode_ = mode;
  return detail_ != nullptr && detail_->GetQueInfo() != nullptr && detail_->GetQueInfo()->GetShmHeader() != nullptr;
}

auto ChanImpl::Send(size_t size, void* data, std::int64_t timeout) -> std::optional<ErrCode> {
  return detail_->Send(size, data, timeout);
}

auto ChanImpl::Recv(size_t* size, void* data, std::int64_t timeout) -> std::optional<ErrCode> {
  return detail_->Recv(size, data, timeout);
}

auto ChanImpl::Pub(size_t size, void* data, std::int64_t timeout) -> std::optional<ErrCode> {
  return detail_->Send(size, data, timeout);
}

auto ChanImpl::Sub(size_t* size, void* data, std::int64_t timeout) -> std::optional<ErrCode> {
  return detail_->Recv(size, data, timeout);
}

auto ChanImpl::UnInited() -> void {
  if (mode_ == kRmode) {
    auto* hdr = detail_->GetQueInfo()->GetShmHeader();
    hdr->DelRecv();
    // memset(hdr->topic_.data(), 0, hdr->topic_.size());
  }
  if (is_locked_) {
    is_locked_ = lockfile_->Unlock();
    if (!is_locked_) {
      SLOG_WARN("ivshmem.shm_ipc", "file \"%s\" unlock failed");
    }
  }
}

ChannelMgr::ChannelMgr() = default;

auto ChannelMgr::GetChannel(topic::Topic topic_id, size_t size, RWMode mode) -> std::shared_ptr<ChanImpl> {
  auto channel = channel_map_.find(topic_id);
  if (channel != channel_map_.end()) {
    return channel->second;
  }

  auto chanimpl = std::shared_ptr<ChanImpl>(new ChanImpl);
  auto status = chanimpl->Inited(topic_id, size, mode);
  if (!status) {
    SLOG_ERROR("ivshmem.shm_ipc", "%s channel init failed", topic::EnumToString(topic_id).c_str());
    return nullptr;
  }
  channel_map_[topic_id] = chanimpl;
  return chanimpl;
}

}  // namespace ivshm
