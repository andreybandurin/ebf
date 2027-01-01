#include <cerrno>
#include <cstring>
#include <type_traits>
#if defined(_WIN32) || defined(_WIN64)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#if !defined(_MSC_VER)
#include <pthread.h>
#endif
#else
#include <fcntl.h>
#include <signal.h>
#include <termios.h>
#include <unistd.h>
#endif
#include "CEBFPlatformDependent.hpp"

namespace ebf {

#if defined(_WIN32) || defined(_WIN64)
template <typename T>
static typename std::enable_if<std::is_same<T, HANDLE>::value, HANDLE>::type
toWinHandle(T value) { return value; }
#if !defined(_MSC_VER)
template <typename T>
static typename std::enable_if<!std::is_same<T, HANDLE>::value, HANDLE>::type
toWinHandle(T value) { return pthread_gethandle(value); }
#endif
#endif

CEBFPlatformDependent::NativeThreadHandle
CEBFPlatformDependent::GetNativeThreadHandle(std::thread& thread) {
#if defined(_WIN32) || defined(_WIN64)
    HANDLE result = nullptr;
    HANDLE nativeHandle = nullptr;
    if (thread.joinable()) nativeHandle = toWinHandle(thread.native_handle());
    if (nativeHandle) {
        ::DuplicateHandle(::GetCurrentProcess(), nativeHandle,
                          ::GetCurrentProcess(), &result, 0, FALSE,
                          DUPLICATE_SAME_ACCESS);
    }
    return result;
#else
    return thread.native_handle();
#endif
}

CEBFPlatformDependent::NativeThreadHandle
CEBFPlatformDependent::GetCurrentNativeThreadHandle() {
#if defined(_WIN32) || defined(_WIN64)
    HANDLE result = nullptr;
    ::DuplicateHandle(::GetCurrentProcess(), ::GetCurrentThread(),
                      ::GetCurrentProcess(), &result, 0, FALSE,
                      DUPLICATE_SAME_ACCESS);
    return result;
#else
    return pthread_self();
#endif
}

bool CEBFPlatformDependent::SameNativeThread(NativeThreadHandle left,
                                             NativeThreadHandle right) {
#if defined(_WIN32) || defined(_WIN64)
    return left && right &&
           ::GetThreadId(static_cast<HANDLE>(left)) ==
               ::GetThreadId(static_cast<HANDLE>(right));
#else
    return pthread_equal(left, right) != 0;
#endif
}

bool CEBFPlatformDependent::IsCurrentNativeThread(NativeThreadHandle handle) {
#if defined(_WIN32) || defined(_WIN64)
    return handle &&
           ::GetThreadId(static_cast<HANDLE>(handle)) == ::GetCurrentThreadId();
#else
    return SameNativeThread(handle, pthread_self());
#endif
}

bool CEBFPlatformDependent::IsValidNativeThreadHandle(NativeThreadHandle handle) {
#if defined(_WIN32) || defined(_WIN64)
    return handle != nullptr;
#else
    (void)handle;
    return true;
#endif
}

void CEBFPlatformDependent::CloseNativeThreadHandle(NativeThreadHandle handle) {
#if defined(_WIN32) || defined(_WIN64)
    if (handle) ::CloseHandle(static_cast<HANDLE>(handle));
#else
    (void)handle;
#endif
}

EEBFResult CEBFPlatformDependent::CancelThread(NativeThreadHandle handle) {
#if defined(__unix__) || defined(__APPLE__)
    return pthread_cancel(handle) == 0 ? EEBFResOk : EEBFResIOError;
#elif defined(_WIN32) || defined(_WIN64)
    if (!IsValidNativeThreadHandle(handle)) return EEBFResIOError;
    if (::CancelSynchronousIo(static_cast<HANDLE>(handle))) return EEBFResOk;
    return ::GetLastError() == ERROR_NOT_FOUND ? EEBFResNotSupported
                                               : EEBFResIOError;
#else
    (void)handle;
    return EEBFResNotSupported;
#endif
}

#if defined(__unix__) || defined(__APPLE__)
static void platformThreadExitHandler(int) { pthread_exit(0); }
#endif

EEBFResult CEBFPlatformDependent::KillThread(NativeThreadHandle handle) {
#if defined(__unix__) || defined(__APPLE__)
    struct sigaction action;
    std::memset(&action, 0, sizeof(action));
    sigemptyset(&action.sa_mask);
    action.sa_handler = platformThreadExitHandler;
    if (sigaction(SIGUSR1, &action, nullptr) != 0) return EEBFResIOError;
    return pthread_kill(handle, SIGUSR1) == 0 ? EEBFResOk : EEBFResIOError;
#elif defined(_WIN32) || defined(_WIN64)
    if (!IsValidNativeThreadHandle(handle)) return EEBFResIOError;
    return ::TerminateThread(static_cast<HANDLE>(handle), 0)
               ? EEBFResOk : EEBFResIOError;
#else
    (void)handle;
    return EEBFResNotSupported;
#endif
}

void CEBFPlatformDependent::LocalTime(const std::time_t& time,
                                      std::tm& localTime) {
#if defined(_WIN32) || defined(_WIN64)
    localtime_s(&localTime, &time);
#else
    localtime_r(&time, &localTime);
#endif
}

EEBFResult CEBFPlatformDependent::OpenSerialPort(
    const std::string& portName, uint32_t baudRate, void*& handle,
    int& descriptor) {
#if defined(_WIN32) || defined(_WIN64)
    std::string deviceName = portName;
    if (deviceName.find("COM") == 0 && deviceName.size() > 4)
        deviceName = "\\\\.\\\\" + deviceName;
    HANDLE port = ::CreateFileA(deviceName.c_str(),
                                GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                OPEN_EXISTING, 0, nullptr);
    if (port == INVALID_HANDLE_VALUE) return EEBFResIOError;
    DCB dcb;
    std::memset(&dcb, 0, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);
    if (!::GetCommState(port, &dcb)) {
        ::CloseHandle(port);
        return EEBFResIOError;
    }
    dcb.BaudRate = baudRate;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_DISABLE;
    dcb.fRtsControl = RTS_CONTROL_DISABLE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    COMMTIMEOUTS timeouts;
    std::memset(&timeouts, 0, sizeof(timeouts));
    timeouts.WriteTotalTimeoutConstant = 5000;
    if (!::SetCommState(port, &dcb) ||
        !::SetCommTimeouts(port, &timeouts)) {
        ::CloseHandle(port);
        return EEBFResIOError;
    }
    ::PurgeComm(port, PURGE_RXCLEAR | PURGE_TXCLEAR);
    handle = port;
    descriptor = -1;
    return EEBFResOk;
#elif defined(__unix__) || defined(__APPLE__)
    const int fd = ::open(portName.c_str(), O_RDWR | O_NOCTTY | O_SYNC);
    if (fd < 0) return EEBFResIOError;
    struct termios tty;
    if (tcgetattr(fd, &tty) != 0) {
        ::close(fd);
        return EEBFResIOError;
    }
    speed_t speed = 0;
    switch (baudRate) {
        case 9600: speed = B9600; break;
        case 19200: speed = B19200; break;
        case 38400: speed = B38400; break;
        case 57600: speed = B57600; break;
        case 115200: speed = B115200; break;
#ifdef B230400
        case 230400: speed = B230400; break;
#endif
        default:
            ::close(fd);
            return EEBFResInvalidArgument;
    }
    if (cfsetispeed(&tty, speed) != 0 || cfsetospeed(&tty, speed) != 0) {
        ::close(fd);
        return EEBFResIOError;
    }
    tty.c_cflag &= ~CSIZE;
    tty.c_cflag |= CS8;
    tty.c_cflag &= ~PARENB;
    tty.c_cflag &= ~CSTOPB;
#ifdef CRTSCTS
    tty.c_cflag &= ~CRTSCTS;
#endif
    tty.c_cflag |= CLOCAL | CREAD;
    tty.c_iflag &= ~(IXON | IXOFF | IXANY);
    tty.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
    tty.c_oflag &= ~OPOST;
    tty.c_cc[VMIN] = 0;
    tty.c_cc[VTIME] = 0;
    if (tcsetattr(fd, TCSANOW, &tty) != 0) {
        ::close(fd);
        return EEBFResIOError;
    }
    tcflush(fd, TCIOFLUSH);
    handle = nullptr;
    descriptor = fd;
    return EEBFResOk;
#else
    (void)portName; (void)baudRate; (void)handle; (void)descriptor;
    return EEBFResNotSupported;
#endif
}

EEBFResult CEBFPlatformDependent::WriteSerialPort(
    void* handle, int descriptor, const char* data, std::size_t size) {
#if defined(_WIN32) || defined(_WIN64)
    HANDLE port = static_cast<HANDLE>(handle);
    std::size_t remaining = size;
    while (remaining > 0) {
        DWORD written = 0;
        const DWORD chunk = static_cast<DWORD>(
            remaining > 0x7FFFFFFF ? 0x7FFFFFFF : remaining);
        if (!::WriteFile(port, data, chunk, &written, nullptr) || written == 0)
            return EEBFResIOError;
        data += written;
        remaining -= written;
    }
    return EEBFResOk;
#elif defined(__unix__) || defined(__APPLE__)
    (void)handle;
    std::size_t remaining = size;
    while (remaining > 0) {
        const ssize_t written = ::write(descriptor, data, remaining);
        if (written < 0) {
            if (errno == EINTR) continue;
            return EEBFResIOError;
        }
        if (written == 0) return EEBFResIOError;
        data += written;
        remaining -= static_cast<std::size_t>(written);
    }
    return EEBFResOk;
#else
    (void)handle; (void)descriptor; (void)data; (void)size;
    return EEBFResNotSupported;
#endif
}

void CEBFPlatformDependent::CloseSerialPort(void*& handle, int& descriptor) {
#if defined(_WIN32) || defined(_WIN64)
    if (handle && static_cast<HANDLE>(handle) != INVALID_HANDLE_VALUE)
        ::CloseHandle(static_cast<HANDLE>(handle));
    handle = nullptr;
    descriptor = -1;
#elif defined(__unix__) || defined(__APPLE__)
    (void)handle;
    if (descriptor >= 0) ::close(descriptor);
    descriptor = -1;
#else
    handle = nullptr;
    descriptor = -1;
#endif
}

}  // namespace ebf
