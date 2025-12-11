#ifndef SHMRINGBUFFER_H
#define SHMRINGBUFFER_H

#include <array>
#include <atomic>
#include <cassert>
#include <condition_variable>
#include <cstring>
#include <future>
#include <iostream>
#include <mutex>
#include <thread>

#include "ivshm_interface/ivshm_topic_defined.h"
#include "ivshm_interface/lwrb/lwrb.h"
#include "ivshm_interface/shm_mmap/mmap.h"

// class ivshm::shm::ShmHeader;
namespace ivshm {

const size_t kDataLength = 64;
const int kTimeount = 10;
class ShmRingBuffer {
 public:
  explicit ShmRingBuffer(const std::string &topic, uint64_t size, RWMode mode) {
    hdl_ = std::make_shared<shm::Handle>(topic, size);  // NOLINT
    if (!hdl_->Valid()) {
      SLOG_ERROR("ivshmem.shm_ipc", "ShmRingBuffer init(%s) failed", topic.c_str());
      return;
    }
    hdr_ = reinterpret_cast<shm::ShmHeader *>(hdl_->Get());
    if (hdr_->total_size_ == 0) {
      hdr_->host_count_ = 0;
      hdr_->total_size_ = size - (sizeof(shm::ShmHeader) + sizeof(ReadWriteLock));
      LWRB_INIT(hdr_->w_ptr, 0);
      LWRB_INIT(hdr_->r_ptr, 0);
      memset(hdr_->host_peer_ids_, -1, shm::kMaxPeerLength * sizeof(int64_t));
    }
    if (mode == kRmode) {
      hdr_->AddRecv();
    } else {
      LWRB_INIT(hdr_->w_ptr, 0);
      LWRB_INIT(hdr_->r_ptr, 0);
    }
    lock_ = reinterpret_cast<ReadWriteLock *>((char *)hdr_ + sizeof(shm::ShmHeader));  // NOLINT
    lock_->Init();
    buffer_ = std::make_shared<lwrb_t>();
    void *buf_data = reinterpret_cast<void *>(reinterpret_cast<char *>(lock_) + sizeof(ReadWriteLock));
    if (LwrbInit(buffer_, buf_data) == 0) {
      SLOG_ERROR("ivshmem.shm_ipc", "ShmRingBuffer init(%s) failed", topic.c_str());
      return;
    };
    buffer_->w_ptr = &hdr_->w_ptr;
    buffer_->r_ptr = &hdr_->r_ptr;
    buffer_->size = hdr_->total_size_;
    SLOG_INFO("ivshmem.shm_ipc",
              "ShmRingBuffer init(%s), total_size_(%ld), w_ptr(%ld), r_ptr(%ld), offset(%ld) success", hdl_->Name(),
              hdr_->total_size_, hdr_->w_ptr.load(), hdr_->r_ptr.load(),
              sizeof(ReadWriteLock) + sizeof(shm::ShmHeader));
  }
  ~ShmRingBuffer() { hdl_->Release(); }

  auto PushBack(void *elem, size_t size, std::int64_t timeout) -> ErrCode;  // insert new event
  auto Pop(void *elem, size_t *size, std::int64_t timeout) -> ErrCode;      // dump contents in the buffer to a string
  auto SetHosts(int64_t *data, size_t size) -> void {
    if (hdr_ != nullptr) {
      memset(hdr_->host_peer_ids_, -1, shm::kMaxPeerLength * sizeof(int64_t));
      hdr_->host_count_ = size;
      memcpy(hdr_->host_peer_ids_, data, size * sizeof(int64_t));
    }
  }
  auto GetShmHandle() -> std::shared_ptr<shm::Handle> & { return hdl_; }
  auto GetShmHeader() -> shm::ShmHeader * { return hdr_; }

 private:
  ShmRingBuffer(const ShmRingBuffer &) = delete;                      // NOLINT
  auto operator=(const ShmRingBuffer &) -> ShmRingBuffer & = delete;  // NOLINT

  // Multiple-writer, multiple-reader lock (write-preferring)
  class ReadWriteLock {
   public:
    void Init() {
      nread_ = nread_timer_ = 0;
      nwrite_ = nwrite_timer_ = 0;
    }

    auto ReadLock(std::int64_t timeout) -> bool {
      if ((nread_ != 0U)) {
        do {
          while (!rcond_.load(std::memory_order_relaxed)) {
            if (nread_timer_.load(std::memory_order_relaxed) >= timeout) {
              return false;
            }
            std::this_thread::sleep_for(std::chrono::microseconds(1));
            nread_timer_.fetch_add(1);
          }
          rcond_.store(false, std::memory_order_relaxed);
        } while ((nread_ != 0U));
      }
      nread_.fetch_add(1, std::memory_order_relaxed);
      return true;
    }

    void ReadUnlock() {
      nread_.fetch_sub(1, std::memory_order_relaxed);
      nread_timer_.store(0);
      // if (nwrite_waiters_ != 0U) wcond_.store(true, std::memory_order_relaxed);
    }

    auto WriteLock(std::int64_t timeout) -> bool {
      if ((nwrite_ != 0U)) {
        do {
          while (!wcond_.load(std::memory_order_relaxed)) {
            if (nwrite_timer_.load(std::memory_order_relaxed) >= timeout) {
              return false;
            }
            std::this_thread::sleep_for(std::chrono::microseconds(1));
            nwrite_timer_.fetch_add(1);
          }
          wcond_.store(false, std::memory_order_relaxed);
        } while ((nwrite_ != 0U));
      }
      nwrite_.fetch_add(1, std::memory_order_relaxed);
      return true;
    }

    void WriteUnlock() {
      nwrite_.fetch_sub(1, std::memory_order_relaxed);
      nwrite_timer_.store(0);
    }

   private:
    std::atomic<bool> rcond_ = false;
    std::atomic<bool> wcond_ = false;
    std::atomic<std::uint32_t> nread_, nread_timer_;
    std::atomic<std::uint32_t> nwrite_, nwrite_timer_;
  };

  shm::ShmHeader *hdr_{};
  ReadWriteLock *lock_{};
  std::shared_ptr<shm::Handle> hdl_;
  std::shared_ptr<lwrb_t> buffer_;
};

inline auto ShmRingBuffer::PushBack(void *elem, size_t size, std::int64_t timeout) -> ErrCode {  // NOLINT
  if (!hdr_->HasRecv()) {
    return kServicePrepareFailed;
  }
  assert(hdr_ != nullptr);
  if (!lock_->WriteLock(timeout)) {
    return kWriteLockFailed;
  }
  auto free_size = LwrbGetFree(buffer_);
  // SLOG_DEBUG("ivshmem.shm_ipc", "PushBack : free_size(%ld), inseart(%ld)", free_size, size + sizeof(size_t));
  if (free_size < size + sizeof(size_t)) {
    lock_->WriteUnlock();
    return kRingBufferSizeNotEnough;
  }
  if (LwrbWrite(buffer_, &size, sizeof(size_t)) != 0 && LwrbWrite(buffer_, elem, size) != 0) {
    lock_->WriteUnlock();
    return kSuccess;
  };
  lock_->WriteUnlock();
  return kRingBufferWriteFailed;
}

inline auto ShmRingBuffer::Pop(void *elem, size_t *size, std::int64_t timeout) -> ErrCode {
  if (!lock_->ReadLock(timeout)) return kReadLockFailed;
  if (LwrbRead(buffer_, size, sizeof(size_t)) == 0) {
    lock_->ReadUnlock();
    return kRingBufferReadFailed;
  };
  // SLOG_DEBUG("ivshmem.shm_ipc", "Pop : get_data_size(%ld)", *size);
  if (LwrbRead(buffer_, elem, *size) == 0) {
    lock_->ReadUnlock();
    return kRingBufferReadFailed;
  };
  lock_->ReadUnlock();
  return kSuccess;
}
}  // namespace ivshm

#endif  // SHMRINGBUFFER_H
