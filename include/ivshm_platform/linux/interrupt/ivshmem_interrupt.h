#ifndef IVSHM_PLATFORM_LINUX_INTERRUPT_IVSHMEM_INTERRUPT_H_
#define IVSHM_PLATFORM_LINUX_INTERRUPT_IVSHMEM_INTERRUPT_H_

#include <fcntl.h>
#include <pthread.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/select.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include "ivshm_interface/common/macros.h"
#include "ivshm_interface/ivshm_topic_defined.h"
#include "ivshm_interface/memory/share_memory.h"
#include "ivshm_platform/linux/interrupt/ivshmem_client.h"
#include "slog/slog.hpp"
#define fcntl64 fcntl

namespace ivshm::detail::sync {

enum class Register : std::uint32_t {
  kIntrMask = 0,
  kIntrStatus = 4,
  kIVPosition = 8,
  kDoorbell = 12,
};

[[maybe_unused]] static auto IsHost() -> bool {
  static auto is_check{false};
  static auto is_host{false};

  auto check = [&] {
    using std::literals::string_view_literals::operator""sv;

    constexpr auto kHostIdentifier{"none"sv};
    constexpr auto kCmd{"systemd-detect-virt"sv};
    constexpr auto kBufferSize{128};
    std::array<char, kBufferSize> buffer{};

    auto pipe = std::shared_ptr<FILE>(::popen(kCmd.data(), "r"), ::pclose);
    if (!pipe) {
      std::stringstream error_ss;
      error_ss << "popen [" << kCmd << "] failed";
      SLOG_FATAL("ivshmem.interrupt", error_ss.str().c_str());
      throw std::runtime_error(error_ss.str());
    }

    while (::fgets(buffer.data(), buffer.size(), pipe.get()) != nullptr) {
      auto len = ::strlen(buffer.data());
      if (len > 0 && buffer[len - 1] == '\n') {
        buffer[len - 1] = '\0';
      }
      is_check = true;
      is_host = static_cast<bool>(kHostIdentifier == buffer.data());
      return;
    }
    SLOG_FATAL("ivshmem.interrupt", "Check system information error");
    throw std::runtime_error("Check system information error");
  };

  if (!is_check) {
    static std::once_flag flag;
    std::call_once(flag, check);
  }
  return is_host;
}

class Interrupt {
 public:
  class IvpciClient {
#define IOCTL_MAGIC ('f')
#define IOCTL_IVPOSITION _IOR(IOCTL_MAGIC, 3, uint32_t)

   public:
    explicit IvpciClient(const std::string& topic) {
      auto iter = ivshm::topic::kVirtualMachineDeviceTopic.find(topic);
      if (iter == ivshm::topic::kVirtualMachineDeviceTopic.end()) {
        SLOG_ERROR("ivshmem.interrupt", "fail topics[%s] not found", topic.c_str());
        return;
      }
      auto [topic_name, dev_path] = *iter;
      auto ivpci_fd = ::open(dev_path.c_str(), O_RDWR);
      if (ivpci_fd == -1) {
        SLOG_ERROR("ivshmem.interrupt", "fail open ivpci device [%d]: %s", errno, dev_path.c_str());
        return;
      }
      auto* mem = ::mmap(nullptr, ivshm::kTotalMemory, PROT_READ | PROT_WRITE, MAP_SHARED, ivpci_fd, 0);
      if (mem == MAP_FAILED) {
        SLOG_ERROR("ivshmem.interrupt", "fail shared memory mmap[%d]: %s, size = %zd", errno, dev_path.c_str(), 0);
        return;
      }

      ivpci_fd_ = ivpci_fd;
      mem_ = mem;
      dev_path_ = iter->second;
      SLOG_INFO("ivshmem.interrupt", "peer_id = %d", OurPeerID());
    }

    ~IvpciClient() {
      ::munmap(mem_, ivshm::kTotalMemory);
      mem_ = nullptr;
      ::close(ivpci_fd_);
      ivpci_fd_ = -1;
    }

    auto Mask(int64_t peer_id, int64_t vector_id) -> void {
      uint32_t value = (((static_cast<int>(peer_id)) & std::numeric_limits<uint16_t>::max()) << kPeerIDMask) |
                       ((static_cast<int>(vector_id) & std::numeric_limits<uint16_t>::max()));
      auto ret = ::write(ivpci_fd_, &value, sizeof(value));
      if (ret <= 0) {
        SLOG_ERROR("ivshmem.interrupt", "fail write vector event [%d]: %s", errno, dev_path_.c_str());
        return;
      }
    }
    [[nodiscard]] auto UnMask(int64_t timeout) const -> bool {  // NOLINT
      int event{0};
      int result = -1;
      fd_set read_fds;
      FD_ZERO(&read_fds);  // NOLINT
      FD_SET(ivpci_fd_, &read_fds);
      struct timeval tms;
      if (timeout > 0) {
        tms.tv_usec = timeout * 1000;  // NOLINT
        result = select(ivpci_fd_ + 1, &read_fds, nullptr, nullptr, &tms);
      } else {
        result = select(ivpci_fd_ + 1, &read_fds, nullptr, nullptr, nullptr);
      }
      if (result == 0 && timeout > 0) {
        SLOG_WARN("ivshmem.interrupt", "timeout: %d", timeout);
        return false;
      }
      if (result < 0) {
        SLOG_ERROR("ivshmem.interrupt", "select() failed: %d", result);
        return false;
      }
      if (result > 0 && FD_ISSET(ivpci_fd_, &read_fds)) {
        auto ret = ::read(ivpci_fd_, &event, sizeof(event));
        if (ret <= 0) {
          SLOG_ERROR("ivshmem.interrupt", "fail read vector event [%d]: %s", errno, dev_path_.c_str());
          return false;
        }
        return true;
      }
      return false;
    }
    auto OurPeerID() -> int64_t {
      if (out_peer_id_.has_value()) {
        return out_peer_id_.value();
      }
      int64_t peer_id{0};
      [[maybe_unused]] auto ret = ioctl(ivpci_fd_, IOCTL_IVPOSITION, &peer_id);
      out_peer_id_ = peer_id;
      return out_peer_id_.value();
    }
    auto GetPeerIDs() -> std::vector<int64_t> {
      std::vector<int64_t> arr;
      auto* shm_header = static_cast<shm::ShmHeader*>(mem_);
      for (std::size_t i = 0; i < shm_header->host_count_; ++i) {
        arr.emplace_back(shm_header->host_peer_ids_[i]);
      }
      peer_ids_ = arr;
      return arr;
    }
    auto SetHandle([[maybe_unused]] const std::shared_ptr<ivshm::shm::Handle>& handle) -> void {}

   private:
    static constexpr auto kPeerIDMask{16};
    int ivpci_fd_{-1};
    std::optional<int64_t> out_peer_id_{std::nullopt};
    std::optional<std::vector<int64_t>> peer_ids_{std::nullopt};
    void* mem_{nullptr};
    std::string dev_path_;
  };

  auto Init(const char* topic) -> bool {
    is_host_ = IsHost();
    if (!is_host_) {
      uioClient_ = std::make_shared<IvpciClient>(topic);
      SLOG_INFO("ivshmem.interrupt", "init ivpciClient %s, peer_id:[%d]", topic, uioClient_->OurPeerID());
      return true;
    }

    if (client_ == nullptr) {
      const std::string socket_path = "/tmp/" + std::string(topic);
      SLOG_INFO("ivshmem.interrupt", "socket_path = %s", socket_path.c_str());
      client_ = std::make_shared<IvshmemClient>(socket_path.c_str());
      if (!IvshmemClientConnect(client_)) {
        SLOG_ERROR("ivshmem.interrupt", "IvshmemClientConnect failed");
        return false;
      }
    }
    auto do_work = [&]() { RefreshIvshmemClient(client_); };

    std::thread refreash(do_work);
    refreash.detach();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));  // NOLINT
    return true;
  }
  auto OurPeerID() -> int64_t {
    if (!is_host_) {
      return uioClient_->OurPeerID();
    }
    if (client_ != nullptr) {
      return client_->local.id;
    }
    return -1;
  }

  auto GetPeerIDs() -> std::vector<int64_t> {
    if (!is_host_) {
      return uioClient_->GetPeerIDs();
    }

    if (client_ != nullptr) {
      return GetAllPeerIDs(client_);
    }
    return {};
  }

  [[nodiscard]] auto Notify(int64_t peer_id, int64_t vector_id) const -> bool {
    if (!is_host_) {
      uioClient_->Mask(peer_id, vector_id);
      return true;
    }

    return IvshmemClientNotify(client_, peer_id, vector_id);
  }

  [[nodiscard]] auto Block(int64_t vector_id, std::int64_t timeout) const -> bool {
    if (!is_host_) {
      return uioClient_->UnMask(timeout);
    }
    return IvshmemClientHandleEventByPeer(client_, static_cast<int>(vector_id), timeout);
  }

  ~Interrupt() {
    if (client_) IvshmemClientClose(client_);
    // client_ = nullptr;
  }

  auto SetHandle([[maybe_unused]] const std::shared_ptr<ivshm::shm::Handle>& handle) -> void {}

 private:
  std::shared_ptr<IvshmemClient> client_;
  // std::shared_ptr<UIOClient> uioClient_;
  std::shared_ptr<IvpciClient> uioClient_;
  bool is_host_{false};
};
}  // namespace ivshm::detail::sync
#endif  // IVSHM_PLATFORM_LINUX_INTERRUPT_IVSHMEM_INTERRUPT_H_
