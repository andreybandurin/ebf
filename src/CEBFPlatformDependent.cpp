/*****************************************************************************
 * CEBFPlatformDependent.hpp - EBF platform abstraction
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://gnu.org>.
 *****************************************************************************/

#include <cerrno>
#include <cstring>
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

CEBFPlatformDependent::NativeThreadHandle
CEBFPlatformDependent::GetNativeThreadHandle(std::thread& thread) {
#if defined(_WIN32) || defined(_WIN64)
    HANDLE result = nullptr;
    HANDLE nativeHandle = nullptr;
    if (thread.joinable()) {
#if defined(_MSC_VER)
        nativeHandle = thread.native_handle();
#else
        nativeHandle = pthread_gethandle(thread.native_handle());
#endif
    }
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

EEBFResult CEBFPlatformDependent::TerminateThread(
    NativeThreadHandle aHandle) {
    EEBFResult ret = EEBFResIOError;
#if defined(_WIN32) || defined(_WIN64)
    if (::TerminateThread(static_cast<HANDLE>(aHandle), 0)) {
        ret = EEBFResOk;
    }
#elif defined(__unix__)
    if (pthread_cancel(aHandle) == 0) {
        ret = EEBFResOk;
    }
#else
    ret = EEBFResNotSupported;
#endif
    return ret;
}

CEBFPlatformDependent::ThreadCancellationState
CEBFPlatformDependent::EnableAsynchronousCancellation() {
    ThreadCancellationState previous = {0, 0};
#if defined(__unix__)
    (void)pthread_setcancelstate(PTHREAD_CANCEL_ENABLE, &previous.mState);
    (void)pthread_setcanceltype(PTHREAD_CANCEL_ASYNCHRONOUS, &previous.mType);
#endif
    return previous;
}

void CEBFPlatformDependent::SetDeferredCancellation() {
#if defined(__unix__)
    (void)pthread_setcanceltype(PTHREAD_CANCEL_DEFERRED, nullptr);
#endif
}

void CEBFPlatformDependent::RestoreCancellationState(
    const ThreadCancellationState& aState) {
#if defined(__unix__)
    (void)pthread_setcanceltype(aState.mType, nullptr);
    (void)pthread_setcancelstate(aState.mState, nullptr);
#else
    (void)aState;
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
    EEBFResult ret = EEBFResNotSupported;
#if defined(__unix__) || defined(__APPLE__)
    ret = pthread_cancel(handle) == 0 ? EEBFResOk : EEBFResIOError;
#elif defined(_WIN32) || defined(_WIN64)
    if (!IsValidNativeThreadHandle(handle)) {
        ret = EEBFResIOError;
    } else if (::CancelSynchronousIo(static_cast<HANDLE>(handle))) {
        ret = EEBFResOk;
    } else {
        ret = ::GetLastError() == ERROR_NOT_FOUND ? EEBFResNotSupported
                                                  : EEBFResIOError;
    }
#else
    (void)handle;
#endif
    return ret;
}

#if defined(__unix__) || defined(__APPLE__)
void CEBFPlatformDependent::ThreadExitHandler(int) { pthread_exit(0); }
#endif

EEBFResult CEBFPlatformDependent::KillThread(NativeThreadHandle handle) {
    EEBFResult ret = EEBFResNotSupported;
#if defined(__unix__) || defined(__APPLE__)
    struct sigaction action;
    std::memset(&action, 0, sizeof(action));
    sigemptyset(&action.sa_mask);
    action.sa_handler = CEBFPlatformDependent::ThreadExitHandler;
    if (sigaction(SIGUSR1, &action, nullptr) == 0) {
        ret = pthread_kill(handle, SIGUSR1) == 0 ? EEBFResOk : EEBFResIOError;
    } else {
        ret = EEBFResIOError;
    }
#elif defined(_WIN32) || defined(_WIN64)
    if (!IsValidNativeThreadHandle(handle)) {
        ret = EEBFResIOError;
    } else {
        ret = ::TerminateThread(static_cast<HANDLE>(handle), 0)
                  ? EEBFResOk
                  : EEBFResIOError;
    }
#else
    (void)handle;
#endif
    return ret;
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
    EEBFResult ret = EEBFResOk;
#if defined(_WIN32) || defined(_WIN64)
    std::string deviceName = portName;
    if (deviceName.find("COM") == 0 && deviceName.size() > 4) {
        deviceName = "\\\\.\\" + deviceName;
    }

    HANDLE port = ::CreateFileA(deviceName.c_str(),
                                GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                OPEN_EXISTING, 0, nullptr);
    if (port == INVALID_HANDLE_VALUE) {
        ret = EEBFResIOError;
    } else {
        DCB dcb;
        std::memset(&dcb, 0, sizeof(dcb));
        dcb.DCBlength = sizeof(dcb);
        if (!::GetCommState(port, &dcb)) {
            ret = EEBFResIOError;
        } else {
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
                ret = EEBFResIOError;
            }
        }

        if (ret == EEBFResOk) {
            ::PurgeComm(port, PURGE_RXCLEAR | PURGE_TXCLEAR);
            handle = port;
            descriptor = -1;
        } else {
            ::CloseHandle(port);
        }
    }
#elif defined(__unix__) || defined(__APPLE__)
    const int fd = ::open(portName.c_str(), O_RDWR | O_NOCTTY | O_SYNC);
    if (fd < 0) {
        ret = EEBFResIOError;
    } else {
        struct termios tty;
        if (tcgetattr(fd, &tty) != 0) {
            ret = EEBFResIOError;
        }

        speed_t speed = 0;
        if (ret == EEBFResOk) {
            switch (baudRate) {
                case 9600: speed = B9600; break;
                case 19200: speed = B19200; break;
                case 38400: speed = B38400; break;
                case 57600: speed = B57600; break;
                case 115200: speed = B115200; break;
#ifdef B230400
                case 230400: speed = B230400; break;
#endif
                default: ret = EEBFResInvalidArgument; break;
            }
        }

        if (ret == EEBFResOk &&
            (cfsetispeed(&tty, speed) != 0 ||
             cfsetospeed(&tty, speed) != 0)) {
            ret = EEBFResIOError;
        }

        if (ret == EEBFResOk) {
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
                ret = EEBFResIOError;
            }
        }

        if (ret == EEBFResOk) {
            tcflush(fd, TCIOFLUSH);
            handle = nullptr;
            descriptor = fd;
        } else {
            ::close(fd);
        }
    }
#else
    (void)portName;
    (void)baudRate;
    (void)handle;
    (void)descriptor;
    ret = EEBFResNotSupported;
#endif
    return ret;
}

EEBFResult CEBFPlatformDependent::WriteSerialPort(
    void* handle, int descriptor, const char* data, std::size_t size) {
    EEBFResult ret = EEBFResOk;
#if defined(_WIN32) || defined(_WIN64)
    HANDLE port = static_cast<HANDLE>(handle);
    std::size_t remaining = size;
    while (remaining > 0 && ret == EEBFResOk) {
        DWORD written = 0;
        const DWORD chunk = static_cast<DWORD>(
            remaining > 0x7FFFFFFF ? 0x7FFFFFFF : remaining);
        if (!::WriteFile(port, data, chunk, &written, nullptr) || written == 0) {
            ret = EEBFResIOError;
        } else {
            data += written;
            remaining -= written;
        }
    }
#elif defined(__unix__) || defined(__APPLE__)
    (void)handle;
    std::size_t remaining = size;
    while (remaining > 0 && ret == EEBFResOk) {
        const ssize_t written = ::write(descriptor, data, remaining);
        if (written < 0) {
            if (errno != EINTR) {
                ret = EEBFResIOError;
            }
        } else if (written == 0) {
            ret = EEBFResIOError;
        } else {
            data += written;
            remaining -= static_cast<std::size_t>(written);
        }
    }
#else
    (void)handle;
    (void)descriptor;
    (void)data;
    (void)size;
    ret = EEBFResNotSupported;
#endif
    return ret;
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
