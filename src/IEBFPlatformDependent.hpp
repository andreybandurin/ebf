#ifndef IEBFPLATFORMDEPENDENT_HPP
#define IEBFPLATFORMDEPENDENT_HPP

#include <thread>
#include <type_traits>

#if defined(_WIN32) || defined(_WIN64)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

/* MinGW builds using winpthreads expose pthread_gethandle(). */
#if !defined(_MSC_VER)
#include <pthread.h>
#endif

namespace ebf {

typedef HANDLE NativeThreadHandle;

namespace detail {

/* Native handles are already HANDLEs with the Win32 thread backend. */
template <typename T>
typename std::enable_if<std::is_same<T, HANDLE>::value, HANDLE>::type
toWinHandle(T aHandle) {
    return aHandle;
}

#if !defined(_MSC_VER)
/* winpthreads uses pthread_t; convert it to the underlying Win32 HANDLE. */
template <typename T>
typename std::enable_if<!std::is_same<T, HANDLE>::value, HANDLE>::type
toWinHandle(T aHandle) {
    return pthread_gethandle(aHandle);
}
#endif

}  // namespace detail

/*
 * Return an owned HANDLE. DuplicateHandle is required because std::thread's
 * native handle is owned by the std::thread object and may be closed when that
 * object is destroyed.
 */
inline NativeThreadHandle getNativeThreadHandle(std::thread& aThread) {
    HANDLE ret = nullptr;
    HANDLE nativeHandle = nullptr;

    if (aThread.joinable()) {
        nativeHandle = detail::toWinHandle(aThread.native_handle());
    }

    if (nativeHandle != nullptr) {
        ::DuplicateHandle(::GetCurrentProcess(), nativeHandle,
                          ::GetCurrentProcess(), &ret, 0, FALSE,
                          DUPLICATE_SAME_ACCESS);
    }

    return ret;
}

/* Get a stable handle to the calling thread, not the pseudo-handle itself. */
inline NativeThreadHandle getCurrentNativeThreadHandle() {
    HANDLE ret = nullptr;

    ::DuplicateHandle(::GetCurrentProcess(), ::GetCurrentThread(),
                      ::GetCurrentProcess(), &ret, 0, FALSE,
                      DUPLICATE_SAME_ACCESS);

    return ret;
}

inline bool sameNativeThread(NativeThreadHandle aLeft,
                             NativeThreadHandle aRight) {
    return aLeft != nullptr && aRight != nullptr &&
           ::GetThreadId(aLeft) == ::GetThreadId(aRight);
}

inline bool isCurrentNativeThread(NativeThreadHandle aHandle) {
    return aHandle != nullptr &&
           ::GetThreadId(aHandle) == ::GetCurrentThreadId();
}

inline bool isValidNativeThreadHandle(NativeThreadHandle aHandle) {
    return aHandle != nullptr;
}

inline void closeNativeThreadHandle(NativeThreadHandle aHandle) {
    if (aHandle != nullptr) {
        ::CloseHandle(aHandle);
    }
}

}  // namespace ebf

#else

/* POSIX headers must be included before opening namespace ebf. */
#include <pthread.h>

namespace ebf {

typedef pthread_t NativeThreadHandle;

inline NativeThreadHandle getNativeThreadHandle(std::thread& aThread) {
    return aThread.native_handle();
}

inline NativeThreadHandle getCurrentNativeThreadHandle() {
    return pthread_self();
}

inline bool sameNativeThread(NativeThreadHandle aLeft,
                             NativeThreadHandle aRight) {
    return pthread_equal(aLeft, aRight) != 0;
}

inline bool isCurrentNativeThread(NativeThreadHandle aHandle) {
    return sameNativeThread(aHandle, pthread_self());
}

/* pthread_t is an opaque value; pthread_self() always supplies a valid one. */
inline bool isValidNativeThreadHandle(NativeThreadHandle) {
    return true;
}

/* pthread_t is a value, not an owned kernel handle. */
inline void closeNativeThreadHandle(NativeThreadHandle) {}

}  // namespace ebf

#endif

#endif  // IEBFPLATFORMDEPENDENT_HPP
