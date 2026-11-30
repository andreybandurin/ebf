/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#ifndef CEBFWATCHDOG_HPP_
#define CEBFWATCHDOG_HPP_

#include <unistd.h>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>

#ifdef _POSIX_VERSION
#include <pthread.h>
namespace std {
typedef pthread_t native_handle_type;
}
#elif defined(_WIN32) || defined(_WIN64)
#include <windows.h>
namespace std {
typedef HANDLE native_handle_type;
}
#else
namespace std {
typedef void* native_handle_type;
}
#endif

#include "EBFGeneral.hpp"

class CEBFramework;
class CTimerMgr;

class CEBFWatchdog {
public:
    CEBFWatchdog(CEBFramework& aEBF, uint32_t aDefaultTimeoutMs);
    virtual ~CEBFWatchdog();

    virtual EEBFResult Init();
    virtual EEBFResult WatchMe();
    virtual EEBFResult WatchMe(uint32_t aTimeoutMs);
    virtual EEBFResult CoolDown();

    CEBFWatchdog(const CEBFWatchdog&) = delete;
    CEBFWatchdog(CEBFWatchdog&&) = delete;
    CEBFWatchdog& operator=(const CEBFWatchdog&) = delete;
    CEBFWatchdog& operator=(CEBFWatchdog&&) = delete;

protected:
    enum EWDState {
        EWDStateNotInited = 0,
        EWDStateIdle,
        EWDStateWatch,
        EWDStateClosing,
        EWDStateMax
    };

    /* Thread function */
    static void exec(CEBFWatchdog* aThis);

    /* Handlers */
    void handleTimeoutExpired();
    void handleCondVarNotify();

    /* Platform-dependent */
    std::native_handle_type getNativeHandle();
    void killWatchedThread();

protected:
    CEBFramework& mEBF;
    std::atomic<EWDState> mState;
    static char const* StrEWDState[];

    const uint32_t mDefaultTimeoutMs;
    std::atomic<uint32_t> mTimeoutMs;

    std::chrono::time_point<std::chrono::system_clock> mStartTime;

    std::thread* mWatchThread = nullptr;
    std::atomic<std::native_handle_type> mWatchedThread;

    std::mutex mCondMutex;
    std::condition_variable mCondVar;

    std::atomic<bool> mSpuriousWakeup;

    std::mutex mFeedbackMutex;
    std::condition_variable mFeedbackVar;
    std::atomic<bool> mFeedbackSpuriousWakeup;

#ifdef EBF_DO_NOT_KILL_MAIN_THREAD
    std::thread* mWorkThread = nullptr;
    std::mutex mWorkMutex;
    std::condition_variable mWorkVar;
    std::atomic<bool> mWorkSpuriousWakeup;
#endif
    std::atomic<bool> mIgnoreLogged;
};

#endif /* CEBFWATCHDOG_HPP_ */
