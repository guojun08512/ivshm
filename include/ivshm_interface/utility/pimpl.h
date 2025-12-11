#pragma once

#include <new>
#include <utility>

#include "ivshm_platform/detail.h"
#include "ivshm_interface/utility/concept.h"

namespace ivshm {

// pimpl small object optimization helpers

template <typename T, typename R = T*>
using IsImplComfortable = ivshm::require<(sizeof(T) <= sizeof(T*)), R>;

template <typename T, typename R = T*>
using IsImplUncomfortable = ivshm::require<(sizeof(T) > sizeof(T*)), R>;

template <typename T, typename... P>
IPC_CONSTEXPR auto make_impl(P&&... params) -> IsImplComfortable<T> {
    T* buf {};
    ::new (&buf) T { std::forward<P>(params)... };
    return buf;
}

template <typename T>
IPC_CONSTEXPR auto impl(T* const (& p)) -> IsImplComfortable<T> {
    return reinterpret_cast<T*>(&const_cast<char &>(reinterpret_cast<char const &>(p)));
}

template <typename T>
IPC_CONSTEXPR auto clear_impl(T* p) -> IsImplComfortable<T, void> {
    if (p != nullptr) impl(p)->~T();
}

template <typename T, typename... P>
IPC_CONSTEXPR auto make_impl(P&&... params) -> IsImplUncomfortable<T> {
    return std::make_unique<T>(std::forward<P>(params)...);
}

template <typename T>
IPC_CONSTEXPR auto clear_impl(T* p) -> IsImplUncomfortable<T, void> {
}

template <typename T>
IPC_CONSTEXPR auto impl(T* const (& p)) -> IsImplUncomfortable<T> {
    return p;
}

template <typename T>
struct pimpl {
    template <typename... P>
    IPC_CONSTEXPR static T* make(P&&... params) {
        return make_impl<T>(std::forward<P>(params)...);
    }

    IPC_CONSTEXPR void clear() {
        clear_impl(static_cast<T*>(const_cast<pimpl*>(this)));
    }
};

} // namespace ivshm
