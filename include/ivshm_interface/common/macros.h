#ifndef IVSHM_COMMON_MACROS_H
#define IVSHM_COMMON_MACROS_H
// NOLINTFILE
// NOLINTBEGIN
#include <cstdlib>
#include <iostream>
#include <memory>
#include <mutex>
#include <new>
#include <type_traits>
#include <utility>
#ifndef DEFINE_TYPE_TRAIT
#define DEFINE_TYPE_TRAIT(name, func)                      \
  template <typename T>                                    \
  struct name {                                            \
    template <typename Class>                              \
    static constexpr bool test(decltype(&Class::func) *) { \
      return true;                                         \
    }                                                      \
    template <typename>                                    \
    static constexpr bool test(...) {                      \
      return false;                                        \
    }                                                      \
                                                           \
    static constexpr bool value = test<T>(nullptr);        \
  };                                                       \
                                                           \
  template <typename T>                                    \
  constexpr bool name<T>::value;

DEFINE_TYPE_TRAIT(HasShutdown, Shutdown)
#endif

// There must be many copy-paste versions of these macros which are same
// things, undefine them to avoid conflict.
#ifndef UNUSED
#define UNUSED(param) (void)param
#endif

#ifndef DISALLOW_COPY_AND_ASSIGN
#define DISALLOW_COPY_AND_ASSIGN(classname) \
  classname(const classname &) = delete;    \
  classname &operator=(const classname &) = delete;
#endif

#ifndef DECLARE_SINGLETON
#define DECLARE_SINGLETON(classname)                                        \
 public:                                                                    \
  static classname *instance(bool create_if_needed = true) {                \
    static classname *inst = nullptr;                                       \
    if (!inst && create_if_needed) {                                        \
      static std::once_flag flag;                                           \
      std::call_once(flag, [&] { inst = new (std::nothrow) classname(); }); \
    }                                                                       \
    return inst;                                                            \
  }                                                                         \
                                                                            \
  static void clean_up() {                                                  \
    auto inst = instance(false);                                            \
    if (inst != nullptr) {                                                  \
      call_shut_down(inst);                                                 \
    }                                                                       \
  }                                                                         \
                                                                            \
 private:                                                                   \
  classname();                                                              \
  DISALLOW_COPY_AND_ASSIGN(classname)
#endif

#if !defined(RETURN_IF_NULL)
#define RETURN_IF_NULL(ptr)          \
  if (ptr == nullptr) {              \
    AWARN << #ptr << " is nullptr."; \
    return;                          \
  }
#endif

namespace ivshm {

template <typename T>
typename std::enable_if<HasShutdown<T>::value>::type call_shut_down(T *inst) {
  inst->Shutdown();
}

template <typename T>
typename std::enable_if<!HasShutdown<T>::value>::type call_shut_down(T *inst) {
  (void)inst;
}

}  // namespace ivshm
// NOLINTEND
#endif  // IVSHM_COMMON_MACROS_H
