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
#include <functional>
#include <memory>
#include <mutex>

#include "IEBFramework.hpp"

class CEBFEventProcessor;
class CEBFAsyncTaskProcessor;
class CEBFWatchdog;
class CEBFTimerMgr;
class CEBFServiceEventConsumer;
class IEBFAsyncTaskEvent;
enum EEBFServiceEvent : unsigned;

class CEBFramework : public IEBFramework {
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
    void SendEvent(const IEBFEvent& aEvent) override;
    void SendEvent(EEBFServiceEvent aCommand);

    EEBFResult StartTimer(const char* aName, uint32_t aTimeoutMs,
                          int32_t aRepeat) override;
    EEBFResult RestartTimer(const char* aName, uint32_t aTimeoutMs,
                            int32_t aRepeat) override;
    EEBFResult StopTimer(const char* aName) override;

    EEBFResult ExecAsyncTask(const IEBFAsyncTask& aTask) override;
    EEBFResult PauseAsyncTask(const char* aName) override;
    EEBFResult ResumeAsyncTask(const char* aName) override;
    EEBFResult AbortAsyncTask(const char* aName) override;
    EEBFResult ExitAsyncTask(const char* aName) override;

    // Timer Manager notifications handling
    void NotifyTimerStarted(
        const std::string& aName,
        const std::chrono::steady_clock::time_point& aEndTime);
    void NotifyTimerExpired(
        const std::string& aName,
        const std::chrono::steady_clock::time_point& aEndTime);

    // Async Task Processor notifications handling
    void NotifyAsyncTaskPending(const std::string& aName, EEBFResult aResult);
    void NotifyAsyncTaskStarted(const std::string& aName, EEBFResult aResult);
    void NotifyAsyncTaskCompleted(const std::string& aName,
                                  const IEBFAsyncTaskEvent& aCompletedEvent);

    const CEBFWatchdog& Watchdog() const { return *mWatchdog; }
    CEBFWatchdog& Watchdog() { return *mWatchdog; }

protected:
    enum EFWState {
        EFWStateNotInitialized = 0,
        EFWStateIdle,
        EFWStateRunnng,
        EFWStatePaused,
        EFWStateClosed,
        EFWStateMax
    };

    EEBFResult init() override;
    void notify();

    void callWatched(const std::function<void()>& aLambda);

    uint32_t getRemainingTime(
        uint32_t aMainloopTimeoutMs,
        const std::chrono::steady_clock::time_point& startTime) const;
    bool sleepThenExit(uint32_t aMainloopTimeoutMs,
                       const std::chrono::steady_clock::time_point& aStartTime);

protected:
    std::atomic<EFWState> mState;
    static const char* StrEFWState[];

    std::shared_ptr<IEBFLogger> mLogger;

    std::shared_ptr<CEBFEventProcessor> mEventProcessor;
    std::shared_ptr<CEBFAsyncTaskProcessor> mAsyncTaskProcessor;
    std::shared_ptr<CEBFServiceEventConsumer> mServiceEventConsumer;

    EEBFLogSeverity mDefaultSeverity;

    std::shared_ptr<CEBFWatchdog> mWatchdog;
    std::shared_ptr<CEBFTimerMgr> mTimerMgr;

    std::mutex mSleepMtx;
    std::condition_variable mSleepCnd;
    bool mSleep = false;
};

#endif /* CEBFRAMEWORK_HPP_ */
