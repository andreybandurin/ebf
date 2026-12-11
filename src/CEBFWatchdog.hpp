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
#error "Unsupported operating system"
#endif

#include <unistd.h>
#include <atomic>
#include <condition_variable>
#include <list>
#include <mutex>
#include <sstream>
#include <thread>

//namespace std {
//::std::string to_string(::std::native_handle_type aVal);
//}

#include "EBFGeneral.hpp"
#include "TEBFTimerEvent.hpp"

#define WATCHER_PREFIX "EBFWD "

class CEBFramework;
class CEBFWatchdog;
class CEBFServiceEvent;
class IEBFTimerExpiredEvent;

EBF_DECLARE_TIMER_EXPIRED_EVENT(CEBFWDTimerExpiredEvent,
                                CEBFWDTimerExpiredEventConsumer)

#ifndef EBF_CALL_WATCHDOG_DIRECTLY
class CEBFWatcher : public CEBFWDTimerExpiredEventConsumer {
#else
class CEBFWatcher {
#endif
public:
    CEBFWatcher(CEBFramework& aEBF, const std::string& aName,
                uint32_t aTimeoutMs);
    virtual ~CEBFWatcher();

    CEBFWatcher(const CEBFWatcher&) = delete;
    CEBFWatcher(CEBFWatcher&& aInstance) = delete;
    CEBFWatcher& operator=(const CEBFWatcher&) = delete;
    CEBFWatcher& operator=(CEBFWatcher&& aInstance) = delete;

    bool operator==(const std::string& aName) const { return mName == aName; }
    bool operator==(const std::native_handle_type& aHandler) const {
        return mWatchedThread == aHandler;
    }
    bool operator==(const IEBFTimerExpiredEvent& aEvent) const {
        return operator==(aEvent.Name());
    }
    const std::string& Name() const { return mName; }

    void WatchMe();
    bool IsWatched() const { return mIsWatched; }
    void CoolDown();
    void AbortWatchedThread();

#ifdef EBF_CALL_WATCHDOG_DIRECTLY
    void HandleEvent(const CEBFWDTimerExpiredEvent& aEvent);
#else
    void HandleEvent(const CEBFWDTimerExpiredEvent& aEvent) override;
#endif

    /* Platform-dependent */
    static std::native_handle_type GetNativeHandle();

protected:
    /* Platform-dependent */
    static void killWatchedThread(std::native_handle_type aHandle);
#ifdef __unix__
    static void threadExitHandler(int);
#endif

protected:
    CEBFramework& mEBF;
    const std::string mName;
    uint32_t mTimeoutMs = EBF_NO_WATCHDOG;
    std::atomic_bool mIsWatched;
    std::native_handle_type mWatchedThread =
        static_cast<std::native_handle_type>(0);
};

class CEBFWatchdog {
public:
    CEBFWatchdog(CEBFramework& aEBF);
    virtual ~CEBFWatchdog();

    CEBFWatchdog(const CEBFWatchdog&) = delete;
    CEBFWatchdog(CEBFWatchdog&&) = delete;
    CEBFWatchdog& operator=(const CEBFWatchdog&) = delete;
    CEBFWatchdog& operator=(CEBFWatchdog&&) = delete;

    virtual EEBFResult Init();
    virtual EEBFResult WatchMe(const std::string& aName, uint32_t aTimeoutMs);
    virtual EEBFResult CoolDown(std::native_handle_type aThread = 0);
    virtual EEBFResult CoolDown(const std::string& aName);

    void HandleTimerExpired(const std::string& aName);
    void HandleWatcherDone(const std::string& aName);

protected:
    /* Thread function */
    void exec();
    /* Spurious wakeup safe notification */
    void notify();

protected:
    CEBFramework& mEBF;
    std::atomic_bool mQuit;

    std::shared_ptr<std::thread> mWatchThread;

    std::list<CEBFWatcher> mWatcherList;
    std::mutex mWatcherListMtx;
    std::list<std::string> mExpiredTimerList;
    std::mutex mExpiredTimerListMtx;
    std::list<std::string> mDoneTimerList;
    std::mutex mDoneTimerListMtx;

    std::mutex mSleepMtx;
    std::condition_variable mSleepVar;
    bool mSleep = false;

#ifndef EBF_DO_NOT_KILL_MAIN_THREAD
    std::native_handle_type mMainThread;
#endif
};

#endif /* CEBFWATCHDOG_HPP_ */
