
#include "ivshm_platform/detail.h"
#if defined(IPC_OS_WINDOWS_)
#include "ivshm_platform/win/shm_win.cpp"  // NOLINT
#elif defined(IPC_OS_LINUX)
#include "ivshm_platform/interrupt/ivshmem_client.c"  // NOLINT
#include "ivshm_platform/posix/shm_posix.cpp"         // NOLINT
#else                                                 /*IPC_OS*/
#error "Unsupported platform."
#endif
