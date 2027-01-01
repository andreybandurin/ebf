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

/* EBF platform abstraction. All OS-specific operations are implemented in the cpp file. */
#ifndef CEBFPLATFORMDEPENDENT_HPP
#define CEBFPLATFORMDEPENDENT_HPP
#include <cstddef>
#include <ctime>
#include <string>
#include <thread>
#include "EBFGeneral.hpp"
#if !defined(_WIN32) && !defined(_WIN64)
#include <pthread.h>
#endif
namespace ebf {
class CEBFPlatformDependent {
public:
    struct ThreadCancellationState {
        int mType;
        int mState;
    };

#if defined(_WIN32) || defined(_WIN64)
    typedef void* NativeThreadHandle;
#else
    typedef pthread_t NativeThreadHandle;
#endif
    static NativeThreadHandle GetNativeThreadHandle(std::thread& aThread);
    static NativeThreadHandle GetCurrentNativeThreadHandle();
    static bool SameNativeThread(NativeThreadHandle aLeft, NativeThreadHandle aRight);
    static bool IsCurrentNativeThread(NativeThreadHandle aHandle);
    static bool IsValidNativeThreadHandle(NativeThreadHandle aHandle);
    static void CloseNativeThreadHandle(NativeThreadHandle aHandle);
    static EEBFResult CancelThread(NativeThreadHandle aHandle);
    static EEBFResult KillThread(NativeThreadHandle aHandle);
    static EEBFResult TerminateThread(NativeThreadHandle aHandle);
    static ThreadCancellationState EnableAsynchronousCancellation();
    static void SetDeferredCancellation();
    static void RestoreCancellationState(
        const ThreadCancellationState& aState);
#if defined(__unix__) || defined(__APPLE__)
    static void ThreadExitHandler(int aSignal);
#endif
    static void LocalTime(const std::time_t& aTime, std::tm& aLocalTime);
    static EEBFResult OpenSerialPort(const std::string& aPortName, uint32_t aBaudRate, void*& aHandle, int& aDescriptor);
    static EEBFResult WriteSerialPort(void* aHandle, int aDescriptor, const char* aData, std::size_t aSize);
    static void CloseSerialPort(void*& aHandle, int& aDescriptor);
};
typedef CEBFPlatformDependent::NativeThreadHandle NativeThreadHandle;
}
#endif