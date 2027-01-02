/*****************************************************************************
 * IEBFrameworkInternal.hpp - Internal EBF framework interface
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#ifndef IEBFRAMEWORKINTERNAL_H
#define IEBFRAMEWORKINTERNAL_H

#include <chrono>
#include <functional>
#include <memory>
#include <string>

#include "CEBFServiceEvent.hpp"
#include "EBFGeneral.hpp"
#include "CEBFPlatformDependent.hpp"
#include "IEBFramework.hpp"

namespace ebf {

class IEBFAsyncTask;
class IEBFAsyncTaskEvent;
class IEBFShutdownParticipant;

/*
 * Internal extension of the public framework API.
 */
class IEBFrameworkInternal : public IEBFramework {
protected:
    IEBFrameworkInternal(uint32_t aDefaultMainloopTimeoutMs,
                         uint32_t aDefaultWatchdogTimeoutMs)
        : IEBFramework(aDefaultMainloopTimeoutMs, aDefaultWatchdogTimeoutMs) {}

public:
    virtual ~IEBFrameworkInternal() = default;

    /* Extension of IEBFramework::SendEvent() */
    using IEBFramework::SendEvent;
    virtual EEBFResult SendEvent(EEBFServiceEvent aCommand) = 0;

    /* User callback lifetime tracking shared by event and async-task workers.
     */
    virtual void EnterUserCallback() = 0;
    virtual void LeaveUserCallback() = 0;
    virtual void WaitForUserCallbacks() = 0;

    /* Watchdog forwarding points. */
    virtual EEBFResult WatchRunThread() = 0;
    virtual EEBFResult CoolDownRunThread() = 0;
    virtual EEBFResult Watch(const std::string& aName, uint32_t aTimeoutMs,
                            const std::function<EEBFResult()>& aKillHandler =
                                std::function<EEBFResult()>()) = 0;
    virtual EEBFResult CoolDown(NativeThreadHandle aThread) = 0;
    virtual EEBFResult CoolDown(const std::string& aName) = 0;
    virtual void NotifyWatchdogTimerExpired(const std::string& aName) = 0;
    virtual void NotifyWatchdogDone(const std::string& aName) = 0;

    /* Shutdown participants interface */
    virtual EEBFResult RegisterShutdownParticipant(
        IEBFShutdownParticipant* aParticipant) = 0;
    virtual bool HasShutdownParticipants() const = 0;

    /* Client callback-involving threads notifications */
    virtual EEBFResult RegisterShutdownThread(
        const NativeThreadHandle& aThread) = 0;
    virtual void UnregisterShutdownThread(NativeThreadHandle aThread) = 0;
    virtual bool IsCurrentThreadRegistered() const = 0;

    /* Timer manager notifications */
    virtual void NotifyTimerStarted(
        const std::string& aName,
        const std::chrono::steady_clock::time_point& aEndTime) = 0;
    virtual void NotifyTimerExpired(
        const std::string& aName,
        const std::chrono::steady_clock::time_point& aEndTime) = 0;

    /* Async task notifications */
    virtual void NotifyAsyncTaskPending(const std::string& aName,
                                        EEBFResult aResult) = 0;
    virtual void NotifyAsyncTaskStarted(const std::string& aName,
                                        EEBFResult aResult) = 0;
    virtual void NotifyAsyncTaskCompleted(
        const std::string& aName,
        const IEBFAsyncTaskEvent& aCompletedEvent) = 0;

    /* Async task work threads activity notifications */
    virtual void NotifyThreadRun() = 0;
    virtual void NotifyThreadFree() = 0;
};

}  // namespace ebf

#endif /* IEBFRAMEWORKINTERNAL_H */
