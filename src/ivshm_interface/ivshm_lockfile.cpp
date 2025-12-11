
#include "ivshm_interface/ivshm_lockfile.h"

#include <fcntl.h>

#include <cstdio>
#include <filesystem>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#include <slog/slog.hpp>

#include "ivshm_platform/detail.h"
#if defined(IPC_OS_WINDOWS_)
#include <windows.h>
#elif defined(IPC_OS_LINUX)
#include <sys/file.h>
#include <unistd.h>
#else /*IPC_OS*/
#error "Unsupported platform."
#endif

namespace ivshm {
#if defined(IPC_OS_WINDOWS_)

namespace {
auto GetWindowsTempPath() -> std::string {
  char temp_path[MAX_PATH];                           // 用于存储临时目录路径
  DWORD pathLen = GetTempPathA(MAX_PATH, temp_path);  // 获取临时目录路径
  return std::string(temp_path);
}
}  // namespace

class LockFileWindowsImpl {
 public:
  explicit LockFileWindowsImpl(const std::string& path)
      : path_(GetWindowsTempPath().append(path).append(".lock")),
        handler_(CreateFile(path_.c_str(), GENERIC_READ | GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                            NULL)) {}
  ~LockFileWindowsImpl() {
    CloseHandle(handler_);
    DeleteFile(path_.c_str());
  }
  [[nodiscard]] auto Lock() const -> bool {
    if (handler_ != nullptr) {
      OVERLAPPED overlapped = {0};
      auto status =
          LockFileEx(handler_, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, MAXDWORD, MAXDWORD, &overlapped);
      return status;
    }
    return false;
  }
  [[nodiscard]] auto Unlock() const -> bool {
    OVERLAPPED overlapped = {0};
    auto status = UnlockFileEx(handler_, 0, MAXDWORD, MAXDWORD, &overlapped);
    return status;
  }
  [[nodiscard]] auto Path() const -> std::string_view { return path_; }

 private:
  std::string path_;
  HANDLE handler_{nullptr};
};
#elif defined(IPC_OS_LINUX)
class LockFileLinuxImpl {
 public:
  explicit LockFileLinuxImpl(const std::string& path)
      : path_(std::string("/tmp/").append(path).append(".lock")),
        handler_(open(path_.c_str(), O_CREAT | O_RDWR, 0666)) {}  // NOLINT
  ~LockFileLinuxImpl() {
    if (handler_ != 0) {
      close(handler_);
      handler_ = -1;
    }
    if (is_locked_) {
      unlink(path_.c_str());
    }
  }
  [[nodiscard]] auto Lock() const -> bool {
    if (handler_ > 0) {
      auto ret = flock(handler_, LOCK_EX | LOCK_NB);
      is_locked_ = (ret == 0);
      return is_locked_;
    }
    return false;
  }
  [[nodiscard]] auto Unlock() const -> bool {
    if (is_locked_) {
      auto ret = flock(handler_, LOCK_UN);
      is_locked_ = (ret != 0);
      return true;
    }
    return is_locked_;
  }
  [[nodiscard]] auto Path() const -> std::string_view { return path_; }

 private:
  std::string path_;
  mutable bool is_locked_{false};
  int handler_{-1};
};
#else /*IPC_OS*/
#error "Unsupported platform."
#endif

class LockFile::Impl {
#if defined(IPC_OS_WINDOWS_)
  using ImplType = LockFileWindowsImpl;
#elif defined(IPC_OS_LINUX)
  using ImplType = LockFileLinuxImpl;
#else /*IPC_OS*/
#error "Unsupported platform."
#endif

 public:
  explicit Impl(const std::string& path) : impl_(std::make_unique<ImplType>(path)) {}

  ~Impl() = default;

  [[nodiscard]] auto Lock() const -> bool { return impl_->Lock(); }

  [[nodiscard]] auto Unlock() const -> bool { return impl_->Unlock(); }

  [[nodiscard]] auto Path() const -> std::string_view { return impl_->Path(); }
 private:
  std::string path_;
  std::unique_ptr<ImplType> impl_;
};

LockFile::LockFile(const std::string& lock_file) : impl_(std::make_unique<Impl>(lock_file)) {}

LockFile::~LockFile() = default;

auto LockFile::Lock() const -> bool { return impl_->Lock(); }

auto LockFile::Unlock() const -> bool { return impl_->Unlock(); }

auto LockFile::Path() const -> std::string_view {
  return impl_->Path();
}
}  // namespace ivshm
