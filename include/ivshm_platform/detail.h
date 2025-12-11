#ifndef IVSHM_PLATFORM_DETAIL_H_
#define IVSHM_PLATFORM_DETAIL_H_

// detect platform

#if defined(WIN64) || defined(_WIN64) || defined(__WIN64__) || defined(WIN32) || defined(_WIN32) || \
    defined(__WIN32__) || defined(__NT__) || defined(WINCE) || defined(_WIN32_WCE)
#define IPC_OS_WINDOWS_
#elif defined(__linux__) || defined(__linux)
#define IPC_OS_LINUX
#elif defined(__QNX__)
#define IPC_OS_QNX_
#elif defined(__APPLE__)
#elif defined(__ANDROID__)
// TBD
#endif

#if defined(__cplusplus)

#include <algorithm>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <tuple>
#include <type_traits>
#include <utility>

// pre-defined

#ifdef IPC_UNUSED
#error "IPC_UNUSED has been defined."
#endif
#ifdef IPC_FALLTHROUGH
#error "IPC_FALLTHROUGH has been defined."
#endif
#ifdef IPC_STBIND
#error "IPC_STBIND has been defined."
#endif
#ifdef IPC_CONSTEXPR
#error "IPC_CONSTEXPR has been defined."
#endif

#if __cplusplus >= 201703L

#define IPC_UNUSED [[maybe_unused]]
#define IPC_FALLTHROUGH [[fallthrough]]
#define IPC_STBIND(A, B, ...) auto [A, B] = __VA_ARGS__
#define IPC_CONSTEXPR constexpr

#else /*__cplusplus < 201703L*/

#if defined(_MSC_VER)
#define IPC_UNUSED __pragma(warning(suppress : 4100 4101 4189))
#elif defined(__GNUC__)
#define IPC_UNUSED __attribute__((__unused__))
#else
#define IPC_UNUSED
#endif

#define IPC_FALLTHROUGH

#define IPC_STBIND(A, B, ...)                           \
  auto tp___ = __VA_ARGS__ auto A = std::get<0>(tp___); \
  auto B = std::get<1>(tp___)

#define IPC_CONSTEXPR inline

#endif /*__cplusplus < 201703L*/

#if __cplusplus >= 201703L

namespace std {

// deduction guides for std::unique_ptr
template <typename T>
unique_ptr(T* ptr) -> unique_ptr<T>;
template <typename T, typename D>
unique_ptr(T* ptr, D&& def) -> unique_ptr<T, std::decay_t<D>>;

}  // namespace std

#else /*__cplusplus < 201703L*/

namespace ivshm {
namespace detail {

// deduction guides for std::unique_ptr
template <typename T>
constexpr auto unique_ptr(T* p) noexcept {
  return std::unique_ptr<T>{p};
}

template <typename T, typename D>
constexpr auto unique_ptr(T* p, D&& d) noexcept {
  return std::unique_ptr<T, std::decay_t<D>>{p, std::forward<D>(d)};
}

// deduction guides for std::unique_lock
template <typename T>
constexpr auto unique_lock(T&& lc) noexcept {
  return std::unique_lock<std::decay_t<T>>{std::forward<T>(lc)};
}

// deduction guides for std::shared_lock
template <typename T>
constexpr auto shared_lock(T&& lc) noexcept {
  return std::shared_lock<std::decay_t<T>>{std::forward<T>(lc)};
}

template <typename T>
constexpr const T&(max)(const T& a, const T& b) {
  return (a < b) ? b : a;
}

template <typename T>
constexpr const T&(min)(const T& a, const T& b) {
  return (b < a) ? b : a;
}

}  // namespace detail
}  // namespace ivshm

#endif  /*__cplusplus < 201703L*/
#endif  // defined(__cplusplus)
#endif  // IVSHM_PLATFORM_DETAIL_H_
