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

#include <atomic>
#include <condition_variable>
#include <list>
#include <mutex>
#include <sstream>
#include <thread>

// namespace std {
//::std::string to_string(::std::thread::native_handle_type aVal);
//}

#include "EBFGeneral.hpp"
#include "IFrameworkInternal.hpp"
#include "IEBFWatchdog.hpp"
#include "TEBFTimerEvent.hpp"

namespace ebf {


#define WATCHER_PREFIX "EBFWD "

class CEBFWatchdog;
class CEBFServiceEvent;

#ifndef EBF_CALL_WATCHDOG_DIRECTLY
class CEBFWatcher : public IEBFTimerExpiredEventConsumer {
#else
class CEBFWatcher {
#endif
public:
    CEBFWatcher(IFrameworkInternal& aEBF, const std::string& aName,
                uint32_t aTimeoutMs);
    virtual ~CEBFWatcher();

    CEBFWatcher(const CEBFWatcher&) = delete;
    CEBFWatcher(CEBFWatcher&& aInstance) = delete;
    CEBFWatcher& operator=(const CEBFWatcher&) = delete;
    CEBFWatcher& operator=(CEBFWatcher&& aInstance) = delete;

    bool operator==(const std::string& aName) const { return mName == aName; }
    bool operator==(const std::thread::native_handle_type& aHandler) const {
        return mWatchedThread == aHandler;
    }
    bool operator==(const CEBFTimerExpiredEvent& aEvent) const {
        return operator==(aEvent.Name());
    }
    const std::string& Name() const { return mName; }

    void WatchMe();
    bool IsWatched() const { return mIsWatched; }
    void CoolDown();
    void AbortWatchedThread();

#ifdef EBF_CALL_WATCHDOG_DIRECTLY
    void HandleEvent(const CEBFTimerExpiredEvent& aEvent);
#else
    void HandleEvent(const CEBFTimerExpiredEvent& aEvent) override;
#endif

    /* Platform-dependent */
    static std::thread::native_handle_type GetNativeHandle();

protected:
    /* Platform-dependent */
    static void killWatchedThread(std::thread::native_handle_type aHandle);
#ifdef __unix__
    static void threadExitHandler(int);
#endif

protected:
    IFrameworkInternal& mEBF;
    const std::string mName;
    uint32_t mTimeoutMs = EBF_NO_WATCHDOG;
    std::atomic_bool mIsWatched;
    std::thread::native_handle_type mWatchedThread =
        std::thread::native_handle_type();
};

class CEBFWatchdog : public IEBFWatchdog {
public:
    CEBFWatchdog(IFrameworkInternal& aEBF);
    virtual ~CEBFWatchdog();

    CEBFWatchdog(const CEBFWatchdog&) = delete;
    CEBFWatchdog(CEBFWatchdog&&) = delete;
    CEBFWatchdog& operator=(const CEBFWatchdog&) = delete;
    CEBFWatchdog& operator=(CEBFWatchdog&&) = delete;

    virtual EEBFResult Init();
    EEBFResult Watch(const std::string& aName, uint32_t aTimeoutMs) override;
    EEBFResult CoolDown(std::thread::native_handle_type aThread = 0) override;
    EEBFResult CoolDown(const std::string& aName) override;

    void NotifyWatchdogTimerExpired(const std::string& aName) override;
    void NotifyWatchdogDone(const std::string& aName) override;

protected:
    /* Thread function */
    void exec();
    /* Spurious wakeup safe notification */
    void notify();

protected:
    std::atomic_bool mQuit;

    std::shared_ptr<std::thread> mWatchThread;

    std::list<CEBFWatcher> mWatcherList;
    std::mutex mWatcherListMtx;
    std::list<std::string> mExpiredTimerList;
    std::mutex mExpiredTimerListMtx;
    std::list<std::string> mDoneTimerList;
    std::mutex mDoneTimerListMtx;

    std::mutex mSleepMtx;
    std::condition_variable mSleepCnd;
    bool mSleep = false;
};


} // namespace ebf

#endif /* CEBFWATCHDOG_HPP_ */
