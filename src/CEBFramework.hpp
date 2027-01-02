/*****************************************************************************
 * CEBFFramework.hpp - Event-Based Framework main class declaration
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

#ifndef CEBFRAMEWORK_HPP_
#define CEBFRAMEWORK_HPP_

#include <atomic>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <memory>
#include <mutex>

#include "IEBFrameworkInternal.hpp"

namespace ebf {

class IEBFEventProcessor;
class IEBFAsyncTaskProcessor;
class IEBFWatchdog;
class IEBFTimerMgr;
class IEBFServiceProcessor;
class IEBFAsyncTaskEvent;

class CEBFramework : public IEBFrameworkInternal {
public:
    CEBFramework(uint32_t aDefaultMainloopTimeoutMs,
                 uint32_t aDefaultWatchdogTimeoutMs,
                 EEBFLogSeverity aDefaultSeverity);
    virtual ~CEBFramework();

    bool NothingToDo() const override;

    EEBFResult Run() override;
    EEBFResult Run(uint32_t aMainloopTimeoutMs) override;
    EEBFResult Pause() override;
    EEBFResult Resume() override;
    EEBFResult Abort() override;
    EEBFResult Exit() override;

    const IEBFLogger& Logger() const override { return *mLogger; }
    IEBFLogger& Logger() override { return *mLogger; }

    EEBFResult SubscribeConsumer(IEBFEventConsumer* aConsumer) override;
    EEBFResult UnsubscribeConsumer(IEBFEventConsumer* aConsumer) override;

    /*
     * Events
     */
    EEBFResult SendEvent(const IEBFEvent& aEvent) override;
    EEBFResult SendEvent(EEBFServiceEvent aCommand) override;

    EEBFResult StartTimer(const char* aName, uint32_t aTimeoutMs,
                          int32_t aRepeat) override;
    EEBFResult RestartTimer(const char* aName, uint32_t aTimeoutMs,
                            int32_t aRepeat) override;
    bool IsTimerActive(const char* aName) const override;
    EEBFResult StopTimer(const char* aName) override;

    EEBFResult ExecAsyncTask(const IEBFAsyncTask& aTask) override;
    EEBFResult ExecAsyncTask(const std::shared_ptr<IEBFAsyncTask>& aTask);

    /* Internal service and shutdown facade. */
    EEBFResult RegisterShutdownParticipant(
        IEBFShutdownParticipant* aParticipant) override;
    EEBFResult RegisterShutdownThread(const NativeThreadHandle& aThread) override;
    void UnregisterShutdownThread(NativeThreadHandle aThread) override;
    bool IsCurrentThreadRegistered() const override;
    bool HasShutdownParticipants() const override;
    EEBFResult Shutdown(uint32_t aPolicy) final;
    EEBFShutdownState ShutdownState() const;
    uint32_t ShutdownPolicy() const;

    // Timer Manager notifications handling
    void NotifyTimerStarted(
        const std::string& aName,
        const std::chrono::steady_clock::time_point& aEndTime) override;
    void NotifyTimerExpired(
        const std::string& aName,
        const std::chrono::steady_clock::time_point& aEndTime) override;

    // Async Task Processor notifications handling
    void NotifyAsyncTaskPending(const std::string& aName,
                                EEBFResult aResult) override;
    void NotifyAsyncTaskStarted(const std::string& aName,
                                EEBFResult aResult) override;
    void NotifyAsyncTaskCompleted(
        const std::string& aName,
        const IEBFAsyncTaskEvent& aCompletedEvent) override;
    void NotifyThreadRun() override;
    void NotifyThreadFree() override;

    /* Active user callbacks are drained after participants start shutdown. */
    void EnterUserCallback() override;
    void LeaveUserCallback() override;
    void WaitForUserCallbacks() override;

    /* Internal watchdog facade; concrete watchdog stays private. */
    EEBFResult WatchRunThread() override;
    EEBFResult CoolDownRunThread() override;
    EEBFResult Watch(const std::string& aName, uint32_t aTimeoutMs,
                     const std::function<EEBFResult()>& aKillHandler =
                         std::function<EEBFResult()>()) override;
    EEBFResult CoolDown(NativeThreadHandle aThread) override;
    EEBFResult CoolDown(const std::string& aName) override;
    void NotifyWatchdogTimerExpired(const std::string& aName) override;
    void NotifyWatchdogDone(const std::string& aName) override;

protected:
    void callWatched(const std::function<void()>& aLambda);

    enum EFWState {
        EFWStateNotInitialized = 0,
        EFWStateIniting,
        EFWStateIdle,
        EFWStateRunnng,
        EFWStatePaused,
        EFWStateClosed,
        EFWStateMax
    };

    EEBFResult init() override;
    void notify();


    uint32_t getRemainingTime(
        uint32_t aMainloopTimeoutMs,
        const std::chrono::steady_clock::time_point& startTime) const;
    bool sleepThenExit(uint32_t aMainloopTimeoutMs,
                       const std::chrono::steady_clock::time_point& aStartTime,
                       bool aWaitEvenIfEvents = false);

protected:
    std::atomic<EFWState> mState;
    static const char* strState(EFWState aState);

    std::shared_ptr<IEBFLogger> mLogger;

    std::shared_ptr<IEBFEventProcessor> mEventProcessor;
    std::shared_ptr<IEBFTimerMgr> mTimerMgr;
    std::shared_ptr<IEBFWatchdog> mWatchdog;
    /* Destroy worker threads before the service processor's shutdown registry.
     */
    std::shared_ptr<IEBFServiceProcessor> mServiceProcessor;
    std::shared_ptr<IEBFAsyncTaskProcessor> mAsyncTaskProcessor;

    EEBFLogSeverity mDefaultSeverity;

    std::mutex mSleepMtx;
    std::condition_variable mSleepCnd;
    bool mSleep = false;

    std::mutex mUserCallbacksMtx;
    std::condition_variable mUserCallbacksCnd;
    std::size_t mActiveUserCallbacks = 0;
};

}  // namespace ebf

#endif /* CEBFRAMEWORK_HPP_ */
