#include <SDKDDKVer.h>
#include <Windows.h>
#include <SetupAPI.h>
#include <stdio.h>
#include <stdlib.h>
#include <tchar.h>
#include <winioctl.h>

#include <atomic>
#include <cstring>
#include <iostream>
#include <string>
#include <unordered_map>

#include "ivshm_interface/ivshm_topic_defined.h"
#include "ivshm_interface/shm_mmap/mmap.h"
#include "ivshm_platform/win/publish.h"
#include "slog/slog.hpp"

#pragma comment(lib, "SetupAPI.lib")
namespace {
// windows multi-thread init device mutex
std::mutex g_mutex;
struct info_t {
  std::atomic<std::int32_t> acc_;
};

// constexpr std::size_t calc_size(std::size_t size) {
//   return ((((size - 1) / alignof(info_t)) + 1) * alignof(info_t)) + sizeof(info_t);
// }

// inline auto& acc_of(void* mem, std::size_t size) {
//   return reinterpret_cast<info_t*>(static_cast<ivshm::byte_t*>(mem) + size - sizeof(info_t))->acc_;
// }

}  // namespace

namespace ivshm {
namespace shm {
inline auto VerifyPeerId(const std::string& real_topic, std::uint16_t peer_id) -> bool {
  constexpr auto kPeerIdBaseOffset{0x100};
  auto iter = topic::kWinTopics.find(real_topic);
  if (iter == topic::kWinTopics.end()) {
    SLOG_ERROR("ivshmem.shm_ipc", "failed topics [%s] not found", real_topic.c_str());
    return false;
  }
  return (peer_id >= ((iter->second + 1) * kPeerIdBaseOffset)) && (peer_id < ((iter->second + 2) * kPeerIdBaseOffset));
}
auto Acquire(std::string real_topic, std::size_t size, unsigned mode) -> std::shared_ptr<IdInfoT> {
  std::lock_guard<std::mutex> lock(g_mutex);
  auto iter = ivshm::topic::kWinTopics.find(real_topic);
  if (iter == ivshm::topic::kWinTopics.end()) {
    SLOG_ERROR("ivshmem.shm_ipc", "fail topics[%s] not found", real_topic.c_str());
    return nullptr;
  }
  auto mem_pre = [&](std::pair<std::string, ivshm::topic::Topic> topic) -> std::shared_ptr<IdInfoT> {
    SP_DEVINFO_DATA devInfoData = {0};
    SP_DEVICE_INTERFACE_DATA devInterfaceData = {0};

    devInfoData.cbSize = sizeof(SP_DEVINFO_DATA);
    devInterfaceData.cbSize = sizeof(SP_DEVICE_INTERFACE_DATA);

    HDEVINFO devInfoSet =
        SetupDiGetClassDevs(NULL, NULL, NULL, DIGCF_PRESENT | DIGCF_ALLCLASSES | DIGCF_DEVICEINTERFACE);

    // Get the first device and assert it to the one we desired.
    if (!SetupDiEnumDeviceInfo(devInfoSet, topic.second, &devInfoData) && GetLastError() != ERROR_NO_MORE_ITEMS) {
      SLOG_ERROR("ivshmem.shm_ipc", "fail SetupDiEnumDeviceInfo errorCode[%d]", GetLastError());
      return nullptr;
    }
    if (!SetupDiEnumDeviceInterfaces(devInfoSet, NULL, &GUID_DEVINTERFACE_IVSHMEM, topic.second, &devInterfaceData)) {
      SLOG_ERROR("ivshmem.shm_ipc", "fail SetupDiEnumDeviceInterfaces errorCode[%d]", GetLastError());
      return nullptr;
    }
    DWORD reqSize = 0;
    SetupDiGetDeviceInterfaceDetail(devInfoSet, &devInterfaceData, NULL, 0, &reqSize, NULL);
    if (!reqSize) {
      SLOG_ERROR("ivshmem.shm_ipc", "fail SetupDiEnumDeviceInterfaces errorCode[%d]", GetLastError());
      return nullptr;
    }
    PSP_DEVICE_INTERFACE_DETAIL_DATA infData = (PSP_DEVICE_INTERFACE_DETAIL_DATA)malloc(reqSize);
    infData->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA);
    if (!SetupDiGetDeviceInterfaceDetail(devInfoSet, &devInterfaceData, infData, reqSize, NULL, NULL)) {
      free(infData);
      SLOG_ERROR("ivshmem.shm_ipc", "fail SetupDiEnumDeviceInterfaces errorCode[%d]", GetLastError());
      return nullptr;
    }

    HANDLE hdl = CreateFile(infData->DevicePath, 0, 0, NULL, OPEN_EXISTING, 0, 0);
    if (hdl == INVALID_HANDLE_VALUE) {
        DWORD errorCode = GetLastError();
        SLOG_ERROR("ivshmem.shm_ipc", "fail to open device, errorCode[%d]", errorCode);
        free(infData);
        SetupDiDestroyDeviceInfoList(devInfoSet);
        return nullptr;
    }
    free(infData);
    SetupDiDestroyDeviceInfoList(devInfoSet);
    if (hdl == INVALID_HANDLE_VALUE) {
      SLOG_ERROR("ivshmem.shm_ipc", "fail SetupDiEnumDeviceInterfaces handle[%d]", hdl);
      return nullptr;
    }
    if (!DeviceIoControl(hdl, IOCTL_IVSHMEM_REQUEST_SIZE, NULL, 1, &size, sizeof(IVSHMEM_SIZE), NULL, NULL)) {
      SLOG_ERROR("ivshmem.shm_ipc", "IOCTL_IVSHMEM_REQUEST_SIZE handle[%d], size = %d", hdl, size);
      return nullptr;
    }
    uint8_t cacheMode = IVSHMEM_CACHE_WRITECOMBINED;
    struct IVSHMEM_MMAP map = {0};
    if (!DeviceIoControl(hdl, IOCTL_IVSHMEM_REQUEST_MMAP, &cacheMode, sizeof(cacheMode), &map, sizeof(IVSHMEM_MMAP),
                         NULL, NULL)) {
      SLOG_ERROR("ivshmem.shm_ipc", "IOCTL_IVSHMEM_REQUEST_MMAP handle[%d], cacheMode = %d", hdl, cacheMode);
      return nullptr;
    }
    return std::make_shared<IdInfoT>(hdl, map.ptr, size, real_topic, std::vector<IVSHMEM_EVENT>{}, map.peerID);
  };
  auto create_event = [](const std::shared_ptr<IdInfoT>& info) -> bool {
    SLOG_INFO("ivshmem.shm_ipc", "create_event handle[%d]", info->handle);
    ULONG ulReturnedLength = 0;
    IVSHMEM_EVENT events[2];
    for (int i = 0; i < 2; i++) {
      events[i].event = CreateEvent(NULL, TRUE, FALSE, NULL);
      events[i].vector = i;
      events[i].singleShot = FALSE;
      if (events[i].event == INVALID_HANDLE_VALUE) {
        SLOG_ERROR("ivshmem", "Failed to create event %d", i);
        // Close other events
        for (int j = 0; j < i; ++j) {
          ::CloseHandle(events[j].event);
        }
        return false;
      }
      if (!DeviceIoControl(info->handle, IOCTL_IVSHMEM_REGISTER_EVENT, &events[i], sizeof(IVSHMEM_EVENT), NULL, 0,
                           &ulReturnedLength, NULL)) {
        SLOG_ERROR("ivshmem.shm_ipc", "Register event failed!");
        ::CloseHandle(events[i].event);
        return false;
      }
      info->events.push_back(events[i]);
    }
  };
  for (const auto& topic_info : ivshm::topic::kWinTopics) {
    auto info = mem_pre(topic_info);
    if (info == nullptr) continue;
    if (!VerifyPeerId(real_topic, info->peer_id_)) {
      Release(info);
      continue;
    }

    auto hdr = reinterpret_cast<ShmHeader*>(info->mem_);
    if (info != nullptr) {
      if (!create_event(info)) return nullptr;
      memset(hdr->topic_.data(), 0, hdr->topic_.size());
      snprintf(hdr->topic_.data(), hdr->topic_.size(), "%s", real_topic.c_str());
      return info;
    }
  }
  return nullptr;
}

auto Release(const std::shared_ptr<IdInfoT>& info) -> std::int32_t {
  if (info == nullptr) {
    SLOG_ERROR("ivshmem.shm_ipc", "fail release: invalid id (null)");
    return -1;
  }
  if (info->mem_ == nullptr || info->size_ == 0) {
    SLOG_ERROR("ivshmem.shm_ipc", "fail release: invalid id (mem = %p, size = %zd)", info->mem_, info->size_);
  } else {
    ::UnmapViewOfFile(static_cast<LPCVOID>(info->mem_));
  }
  if (info->handle == NULL) {
    SLOG_ERROR("ivshmem.shm_ipc", "fail release: invalid id (h = null)");
  } else {
    ::CloseHandle(info->handle);
  }
  return 0;
}

void Remove(const std::shared_ptr<IdInfoT>& info, int64_t peer_id, int64_t vetor_id) {
  if (info == nullptr) {
    SLOG_ERROR("ivshmem.shm_ipc", "fail release: invalid id (null)");
    return;
  }
  Release(info);
}

void Remove(char const* name) {
  // Do Nothing.
}

bool Notify(const std::shared_ptr<IdInfoT>& info, int peer_id, int vetor_id) {
  std::lock_guard<std::mutex> lock(g_mutex);
  ULONG ulReturnedLength = 0;
  IVSHMEM_RING ring;
  ring.peerID = peer_id;
  ring.vector = vetor_id;
if (!DeviceIoControl(info->handle, IOCTL_IVSHMEM_RING_DOORBELL, &ring, sizeof(IVSHMEM_RING), NULL, 0,
                        &ulReturnedLength, NULL)) {
    return false;
}
  return true;
}

DWORD WaitForEvents(HANDLE events[], DWORD timeout) {
  DWORD tms = timeout;
  if (timeout == -1) {
    tms = INFINITE;  // 无限等待
  } else if (timeout < 0) {
    SLOG_ERROR("ivshmem", "Invalid timeout value: %d", timeout);
    return WAIT_FAILED;  // 如果timeout是负数，返回失败
  }
  // 等待多个事件
  DWORD ret = WaitForMultipleObjects(2, events, FALSE, tms);  // FALSE表示等待任何一个事件
  switch (ret) {
    case WAIT_TIMEOUT:
      return WAIT_TIMEOUT;  // 超时未触发
    case WAIT_ABANDONED_0:
    case WAIT_FAILED:
      SLOG_ERROR("ivshmem", "Unexpected error while waiting for events");
      return WAIT_FAILED;  // 发生错误
    default:
      // 返回触发的事件的索引
      auto triggeredIndex = ret - WAIT_OBJECT_0;
      ResetEvent(events[triggeredIndex]);
      return triggeredIndex;
  }
}

bool Block(const std::shared_ptr<IdInfoT>& info, int vetor_id, std::int64_t timeout) {
  DWORD tms = timeout;
  if (timeout == -1) {
    tms = INFINITE;
  }
  HANDLE events[] = {info->events[0].event, info->events[1].event};
  auto eventIndex = WaitForEvents(events, tms);
  return eventIndex == vetor_id;
}

auto OurPeerID(const std::shared_ptr<IdInfoT>& info) -> int64_t { return info->peer_id_; }
}  // namespace shm
}  // namespace ivshm
