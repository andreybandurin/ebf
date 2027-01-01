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