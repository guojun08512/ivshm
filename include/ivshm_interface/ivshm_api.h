#ifndef IVSHM_SERVER_API
#define IVSHM_SERVER_API

#include <memory>
#include <optional>
#include <unordered_map>
#include <utility>

#include "ivshm_interface/common/export.h"
#include "ivshm_interface/ivshm_detail.h"
#include "ivshm_interface/ivshm_lockfile.h"
#include "ivshm_interface/ivshm_topic_defined.h"
#include "ivshm_interface/shm_mmap/mmap.h"

namespace ivshm {

class IPC_EXPORT ChannelMgr;

class IPC_EXPORT ChanImpl {
 public:
  auto Send(size_t size, void* data, std::int64_t timeout) -> std::optional<ErrCode>;
  auto Recv(size_t* size, void* data, std::int64_t timeout) -> std::optional<ErrCode>;
  auto Pub(size_t size, void* data, std::int64_t timeout) -> std::optional<ErrCode>;
  auto Sub(size_t* size, void* data, std::int64_t timeout) -> std::optional<ErrCode>;
  auto UnInited() -> void;  // 服务端标识，关闭需要设置为false，发送端停止发送。
 private:
  friend class ChannelMgr;
  ChanImpl();
  auto Inited(topic::Topic topic_id, size_t cap, RWMode mode) -> bool;
  RWMode mode_;
  std::shared_ptr<DetailImpl> detail_;
  bool is_locked_{false};
  std::shared_ptr<LockFile> lockfile_;
};

class IPC_EXPORT ChannelMgr {
 public:
  auto GetChannel(topic::Topic topic_id, size_t size, RWMode mode) -> std::shared_ptr<ChanImpl>;

 private:
  std::unordered_map<topic::Topic, std::shared_ptr<ChanImpl>> channel_map_;
  DECLARE_SINGLETON(ChannelMgr);
};

}  // namespace ivshm

#endif  // IVSHM_SERVER_API