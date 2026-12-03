/******************************************************************************
 * CEBFWatchdog.hpp - EBF Watchdog functionality classes declaration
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

#ifndef CEBFWATCHDOG_HPP_
#define CEBFWATCHDOG_HPP_

#include <unistd.h>
#include <atomic>
#include <condition_variable>
#include <list>
#include <mutex>
#include <thread>

#ifdef __unix__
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

#include "CEBFServiceEvent.hpp"
#include "EBFGeneral.hpp"

class CEBFramework;
class CEBFWatchdog;

class CEBFWatcher {
public:
    CEBFWatcher(const std::string& aName, uint32_t aTimeoutMs)
        : mName(aName), mTimeoutMs(aTimeoutMs), mIsWatched(false) {}
    virtual ~CEBFWatcher() { Abort(); }

    CEBFWatcher(const CEBFWatcher&) = delete;
    CEBFWatcher(CEBFWatcher&& aInstance)
        : mName(std::forward(aInstance.mName)),
          mTimeoutMs(std::forward(aInstance.mTimeoutMs)),
          mIsWatched(std::forward(aInstance.mIsWatched)),
          mWatchedThread(std::forward(aInstance.mWatchedThread)) {
        aInstance.mIsWatched = false;
        aInstance.mWatchedThread = 0;
    }
    CEBFWatcher& operator=(const CEBFWatcher&) = delete;
    CEBFWatcher& operator=(CEBFWatcher&& aInstance) {
        if (this != &aInstance) {
            mName = std::forward(aInstance.mName);
            mTimeoutMs = std::forward(aInstance.mTimeoutMs);
            mIsWatched = std::forward(aInstance.mIsWatched);
            mWatchedThread = std::forward(aInstance.mWatchedThread);
            aInstance.mIsWatched = false;
            aInstance.mWatchedThread = 0;
        }
    }

    bool operator==(const std::string& aName) const { return mName == aName; }
    bool operator==(const CEBFTimoutExpiredEvent& aEvent) const {
        return *this == aEvent.Data();
    }

    void WatchMe() {
        if (!mIsWatched) {
            mIsWatched = true;
            mWatchedThread = getNativeHandle();
        }
    }
    bool IsWatched() const { return mIsWatched; }
    void CoolDown() {
        if (mIsWatched) {
            mIsWatched = false;
            mWatchedThread = 0;
        }
    }
    void AbortWatchedThread() {
        if (mIsWatched) {
            killWatchedThread();
            mIsWatched = false;
            mWatchedThread = 0;
        }
    }

protected:
    /* Platform-dependent */
    std::native_handle_type getNativeHandle();
    void killWatchedThread();

protected:
    std::string mName;
    uint32_t mTimeoutMs = EBF_NO_WATCHDOG;
    std::atomic_bool mIsWatched;
    std::native_handle_type mWatchedThread = 0;
};

class CEBFWatchdog : public IEBFTimerExpiredEventConsumer {
public:
    CEBFWatchdog(CEBFramework& aEBF, uint32_t aDefaultTimeoutMs);
    virtual ~CEBFWatchdog();

    CEBFWatchdog(const CEBFWatchdog&) = delete;
    CEBFWatchdog(CEBFWatchdog&&) = delete;
    CEBFWatchdog& operator=(const CEBFWatchdog&) = delete;
    CEBFWatchdog& operator=(CEBFWatchdog&&) = delete;

    virtual EEBFResult Init();
    virtual EEBFResult WatchMe();
    virtual EEBFResult WatchMe(uint32_t aTimeoutMs);
    virtual EEBFResult CoolDown();

    void HandleEvent(const CEBFTimoutExpiredEvent& aEvent) override;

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

protected:
    CEBFramework& mEBF;
    std::atomic<EWDState> mState;
    static char const* StrEWDState[];

    const uint32_t mDefaultTimeoutMs;
    std::atomic<uint32_t> mTimeoutMs;

    //    std::chrono::time_point<std::chrono::system_clock> mStartTime;

    std::shared_ptr<std::thread> mWatchThread = nullptr;
    std::atomic<std::native_handle_type> mWatchedThread;

    std::mutex mWatcherMtx;
    std::list<std::shared_ptr<CEBFWatcher>> mWatherList;

    std::mutex mCondMutex;
    std::condition_variable mCondVar;

    std::atomic<bool> mSpuriousWakeup;

    std::mutex mStartedVarMtx;
    std::condition_variable mStartedVar;
    std::atomic<bool> mStarted;

#ifdef EBF_DO_NOT_KILL_MAIN_THREAD
    std::thread* mWorkThread = nullptr;
    std::mutex mWorkMutex;
    std::condition_variable mWorkVar;
    std::atomic<bool> mWorkSpuriousWakeup;
#endif
    std::atomic<bool> mIgnoreLogged;
};

#endif /* CEBFWATCHDOG_HPP_ */
