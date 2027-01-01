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

#include "EBFGeneral.hpp"
#include "IEBFShutdownParticipant.hpp"
#include "IEBFWatchdog.hpp"
#include "TEBFTimerEvent.hpp"

namespace ebf {

#define WATCHER_PREFIX "_EBF:WD "

class CEBFWatchdog;
class CEBFServiceEvent;
class IEBFrameworkInternal;

#ifndef EBF_CALL_WATCHDOG_DIRECTLY
class CEBFWatcher : public IEBFTimerExpiredEventConsumer {
#else
class CEBFWatcher {
#endif
public:
    CEBFWatcher(IEBFrameworkInternal& aEBF, const std::string& aName,
                uint32_t aTimeoutMs);
    virtual ~CEBFWatcher();

    CEBFWatcher(const CEBFWatcher&) = delete;
    CEBFWatcher(CEBFWatcher&& aInstance) = delete;
    CEBFWatcher& operator=(const CEBFWatcher&) = delete;
    CEBFWatcher& operator=(CEBFWatcher&& aInstance) = delete;

    bool operator==(const std::string& aName) const { return mName == aName; }
    bool IsTimer(const std::string& aName) const { return mTimerName == aName; }
    const std::string& TimerName() const { return mTimerName; }
    bool operator==(const NativeThreadHandle& aHandler) const {
        return CEBFPlatformDependent::SameNativeThread(mWatchedThread, aHandler);
    }
    bool operator==(const CEBFTimerExpiredEvent& aEvent) const {
        return operator==(aEvent.Name());
    }
    const std::string& Name() const { return mName; }

    EEBFResult WatchMe(const WatchdogKillHandler& aKillHandler =
                           WatchdogKillHandler());
    bool IsWatched() const { return mIsWatched; }
    bool IsCurrentThread() const {
        return CEBFPlatformDependent::IsCurrentNativeThread(mWatchedThread);
    }
    void CoolDown();
    void Unwatch();
    void AbortWatchedThread();
    void SetKillHandler(const WatchdogKillHandler& aKillHandler) {
        mKillHandler = aKillHandler;
    }

#ifdef EBF_CALL_WATCHDOG_DIRECTLY
    void HandleEvent(const CEBFTimerExpiredEvent& aEvent);
#else
    void HandleEvent(const CEBFTimerExpiredEvent& aEvent) override;
#endif


protected:

protected:
    IEBFrameworkInternal& mEBF;
    const std::string mName;
    const std::string mTimerName;
    uint32_t mTimeoutMs = EBF_NO_WATCHDOG;
    std::atomic_bool mIsWatched;
    WatchdogKillHandler mKillHandler;
    NativeThreadHandle mWatchedThread = NativeThreadHandle();
};

class CEBFWatchdog : public IEBFWatchdog, public IEBFShutdownParticipant {
public:
    CEBFWatchdog(IEBFrameworkInternal& aEBF);
    virtual ~CEBFWatchdog();

    CEBFWatchdog(const CEBFWatchdog&) = delete;
    CEBFWatchdog(CEBFWatchdog&&) = delete;
    CEBFWatchdog& operator=(const CEBFWatchdog&) = delete;
    CEBFWatchdog& operator=(CEBFWatchdog&&) = delete;

    EEBFResult Watch(const std::string& aName, uint32_t aTimeoutMs,
                     const WatchdogKillHandler& aKillHandler =
                         WatchdogKillHandler()) override;
    EEBFResult CoolDown(
        NativeThreadHandle aThread = NativeThreadHandle()) override;
    EEBFResult CoolDown(const std::string& aName) override;

    void NotifyWatchdogTimerExpired(const std::string& aName) override;
    void NotifyWatchdogDone(const std::string& aName) override;

    /* IEBFShutdownParticipant */
    EEBFResult PrepareShutdown(uint32_t aPolicy) override;
    EEBFResult StartShutdown() override;
    EEBFResult WaitForShutdownComplete(
        std::shared_ptr<CEBFShutdownWaitContext> aContext) override;
    EEBFResult FinalizeShutdown() override;
    void NotifyOnPolicyChange(uint32_t aNewPolicy) override;

protected:
    EEBFResult init() override;
    /* Thread function */
    void exec();
    /* Spurious wakeup safe notification */
    void notify();

protected:
    std::atomic_bool mQuit;
    std::atomic_bool mShutdownPrepared;
    std::atomic_bool mShutdownRequested;

    std::mutex mShutdownMtx;
    std::shared_ptr<CEBFShutdownWaitContext> mShutdownWaitContext;
    bool mThreadExited;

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

}  // namespace ebf

#endif /* CEBFWATCHDOG_HPP_ */
