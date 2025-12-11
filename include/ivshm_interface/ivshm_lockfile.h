#ifndef IVSHM_PLATFORM_IVSHMEM_LOCKFILE_H_
#define IVSHM_PLATFORM_IVSHMEM_LOCKFILE_H_

#include <memory>
#include <string>
#include <string_view>

#include "ivshm_interface/common/export.h"
namespace ivshm {
class IPC_EXPORT LockFile {
 public:
  explicit LockFile(const std::string &lock_file);
  ~LockFile();
  [[nodiscard]] auto Lock() const -> bool;
  [[nodiscard]] auto Unlock() const -> bool;
  [[nodiscard]] auto Path() const -> std::string_view;

 private:
  class Impl;
  std::unique_ptr<Impl> impl_;
};
}  // namespace ivshm

#endif  // IVSHM_PLATFORM_IVSHMEM_LOCKFILE_H_
