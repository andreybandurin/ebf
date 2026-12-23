#ifndef IEBFPALFORMDEPENDENT_HPP
#define IEBFPALFORMDEPENDENT_HPP

#include <thread>
#include <type_traits>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

// MinGW / GCC / Clang w/ pthread
// NOT for MSVC / Clang-cl
#if !defined(_MSC_VER)
#include <pthread.h>
#endif

namespace ebf {
typedef HANDLE NativeThreadHandle;

namespace detail {
// 1. For MSVC / Clang-cl / MinGW w/ win32 threads
template <typename T>
typename std::enable_if<std::is_same<T, HANDLE>::value, HANDLE>::type
toWinHandle(T aHandle) {
    return aHandle;
}

// For MinGW / GCC / Clang w/ winpthreads
template <typename T>
typename std::enable_if<!std::is_same<T, HANDLE>::value, HANDLE>::type
toWinHandle(T aHandle) {
    return pthread_gethandle(aHandle);
}
}  // namespace detail

inline NativeThreadHandle getNativeThreadHandle(std::thread& t) {
    return detail::toWinHandle(t.native_handle());
}

#else
// Linux, macOS, BSD (GCC, Clang)
#include <pthread.h>

typedef pthread_t NativeThreadHandle;

inline NativeThreadHandle getNativeThreadHandle(std::thread& aThread) {
    return aThread.native_handle();
}
#endif

#endif  // IEBFPALFORMDEPENDENT_HPP
