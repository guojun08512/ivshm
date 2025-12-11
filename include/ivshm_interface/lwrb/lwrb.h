#ifndef LWRB_HDR_H
#define LWRB_HDR_H

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
/**
 * \brief           Size variable for all library operations.
 * Default value is set to be `unsigned 32-bits` type
 */
using lwrb_sz_t = std::uint64_t;

#define LWRB_INIT(var, val) std::atomic_init(&(var), static_cast<std::uint64_t>(val))
/**
 * \brief           Event type for buffer operations
 */
using lwrb_evt_type_t = enum lwrb_evt_enum {
  kLwrbEvtRead,  /*!< Read event */
  kLwrbEvtWrite, /*!< Write event */
  kLwrbEvtReset, /*!< Reset event */
};

/**
 * \brief           Buffer structure forward declaration
 */
struct lwrb_t;

/**
 * \brief           Event callback function type
 * \param[in]       buff: Buffer handle for event
 * \param[in]       evt: Event type
 * \param[in]       bp: Number of bytes written or read (when used), depends on event type
 */
using lwrb_evt_fn = void (*)(const std::shared_ptr<lwrb_t>& buff, lwrb_evt_type_t, lwrb_sz_t);

/* List of flags */
#define LWRB_FLAG_READ_ALL ((uint16_t)0x0001)
#define LWRB_FLAG_WRITE_ALL ((uint16_t)0x0001)

/**
 * \brief           Buffer structure
 */
struct lwrb_t {
  uint8_t* buff;  /*!< Pointer to buffer data. Buffer is considered initialized when `buff != NULL` and `size > 0` */
  lwrb_sz_t size; /*!< Size of buffer data. Size of actual buffer is `1` byte less than value holds */
  std::atomic<std::uint64_t>* r_ptr; /*!< Next read pointer.
                              Buffer is considered empty when `r == w` and full when `w == r - 1` */
  std::atomic<std::uint64_t>* w_ptr; /*!< Next write pointer.
                              Buffer is considered empty when `r == w` and full when `w == r - 1` */
  lwrb_evt_fn evt_fn;                /*!< Pointer to event callback function */
  void* arg;                         /*!< Event custom user argument */
};

auto LwrbInit(const std::shared_ptr<lwrb_t>& buff, void* buffdata) -> uint8_t;
auto LwrbIsReady(const std::shared_ptr<lwrb_t>& buff) -> uint8_t;
void LwrbFree(const std::shared_ptr<lwrb_t>& buff);
void LwrbReset(const std::shared_ptr<lwrb_t>& buff);
void LwrbSetEvtFn(const std::shared_ptr<lwrb_t>& buff, lwrb_evt_fn evt_fn);
void LwrbSetArg(const std::shared_ptr<lwrb_t>& buff, void* arg);
auto LwrbGetArg(const std::shared_ptr<lwrb_t>& buff) -> void*;

/* Read/Write functions */
auto LwrbWrite(const std::shared_ptr<lwrb_t>& buff, const void* data, lwrb_sz_t btw) -> lwrb_sz_t;
auto LwrbRead(const std::shared_ptr<lwrb_t>& buff, void* data, lwrb_sz_t btr) -> lwrb_sz_t;
auto LwrbPeek(const std::shared_ptr<lwrb_t>& buff, lwrb_sz_t skip_count, void* data, lwrb_sz_t btp) -> lwrb_sz_t;

/* Extended read/write functions */
auto LwrbWriteEx(const std::shared_ptr<lwrb_t>& buff, const void* data, lwrb_sz_t btw, lwrb_sz_t* bwritten,
                 uint16_t flags) -> uint8_t;
auto LwrbReadEx(const std::shared_ptr<lwrb_t>& buff, void* data, lwrb_sz_t btr, lwrb_sz_t* bread, uint16_t flags)
    -> uint8_t;

/* Buffer size information */
auto LwrbGetFree(const std::shared_ptr<lwrb_t>& buff) -> lwrb_sz_t;
auto LwrbGetFull(const std::shared_ptr<lwrb_t>& buff) -> lwrb_sz_t;

/* Read data block management */
auto LwrbGetLinearBlockReadAddress(const std::shared_ptr<lwrb_t>& buff) -> void*;
auto LwrbGetLinearBlockReadLength(const std::shared_ptr<lwrb_t>& buff) -> lwrb_sz_t;
auto LwrbSkip(const std::shared_ptr<lwrb_t>& buff, lwrb_sz_t len) -> lwrb_sz_t;

/* Write data block management */
auto LwrbGetLinearBlockWriteAddress(const std::shared_ptr<lwrb_t>& buff) -> void*;
auto LwrbGetLinearBlockWriteLength(const std::shared_ptr<lwrb_t>& buff) -> lwrb_sz_t;
auto LwrbAdvance(const std::shared_ptr<lwrb_t>& buff, lwrb_sz_t len) -> lwrb_sz_t;

/* Search in buffer */
auto LwrbFind(const std::shared_ptr<lwrb_t>& buff, const void* bts, lwrb_sz_t len, lwrb_sz_t start_offset,
              lwrb_sz_t* found_idx) -> uint8_t;
auto LwrbOverwrite(const std::shared_ptr<lwrb_t>& buff, const void* data, lwrb_sz_t btw) -> lwrb_sz_t;
auto LwrbMove(std::shared_ptr<lwrb_t>& dest, std::shared_ptr<lwrb_t>& src) -> lwrb_sz_t;

#endif /* LWRB_HDR_H */
