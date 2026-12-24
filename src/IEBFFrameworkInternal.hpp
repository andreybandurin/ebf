/*****************************************************************************
 * IEBFFrameworkInternal.hpp - Internal EBF framework interface
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#ifndef IEBFFRAMEWORKINTERNAL_HPP_
#define IEBFFRAMEWORKINTERNAL_HPP_

#include <chrono>
#include <memory>
#include <string>

#include "IEBFPlatformDependent.hpp"
#include "IEBFramework.hpp"

namespace ebf {

class IEBFAsyncTask;
class IEBFAsyncTaskEvent;
class IEBFShutdownParticipant;

/*
 * Internal extension of the public framework API.
 *
 * Concrete processors receive this interface instead of depending on
 * CEBFramework. The methods below are framework-side forwarding points:
 * CEBFramework implements them by delegating to its owned components.
 */
class IEBFFrameworkInternal : public IEBFramework {
protected:
    IEBFFrameworkInternal(uint32_t aDefaultMainloopTimeoutMs,
                          uint32_t aDefaultWatchdogTimeoutMs)
        : IEBFramework(aDefaultMainloopTimeoutMs, aDefaultWatchdogTimeoutMs) {}

public:
    virtual ~IEBFFrameworkInternal() = default;

    /* User callback lifetime tracking shared by event and async-task workers.
     */
    virtual void EnterUserCallback() = 0;
    virtual void LeaveUserCallback() = 0;
    virtual void WaitForUserCallbacks() = 0;

    /* Event processor forwarding points. */
    virtual void Tick() = 0;
    virtual bool IsEventProcessingInProgress() const = 0;
    virtual bool IsEventQueueEmpty() const = 0;

    /* Async task processor forwarding point. */
    using IEBFramework::ExecAsyncTask;
    virtual EEBFResult ExecAsyncTask(
        const std::shared_ptr<IEBFAsyncTask>& aTask) = 0;

    /* Watchdog forwarding points. */
    virtual EEBFResult Watch(const std::string& aName, uint32_t aTimeoutMs) = 0;
    virtual EEBFResult CoolDown(NativeThreadHandle aThread) = 0;
    virtual EEBFResult CoolDown(const std::string& aName) = 0;
    virtual void NotifyWatchdogTimerExpired(const std::string& aName) = 0;
    virtual void NotifyWatchdogDone(const std::string& aName) = 0;

    /* Service processor and shutdown forwarding points. */
    virtual EEBFResult InitServiceProcessor() = 0;
    virtual EEBFResult RegisterShutdownParticipant(
        IEBFShutdownParticipant* aParticipant) = 0;
    virtual EEBFResult RegisterShutdownThread(NativeThreadHandle& aThread) = 0;
    virtual void UnregisterShutdownThread(NativeThreadHandle aThread) = 0;
    virtual bool IsCurrentThreadRegistered() const = 0;
    virtual bool HasShutdownParticipants() const = 0;
    virtual EEBFResult Shutdown(uint32_t aPolicy) = 0;
    virtual EEBFShutdownState ShutdownState() const = 0;
    virtual uint32_t ShutdownPolicy() const = 0;

    /* Timer manager notifications. */
    virtual void NotifyTimerStarted(
        const std::string& aName,
        const std::chrono::steady_clock::time_point& aEndTime) = 0;
    virtual void NotifyTimerExpired(
        const std::string& aName,
        const std::chrono::steady_clock::time_point& aEndTime) = 0;

    /* Async task notifications. */
    virtual void NotifyAsyncTaskPending(const std::string& aName,
                                        EEBFResult aResult) = 0;
    virtual void NotifyAsyncTaskStarted(const std::string& aName,
                                        EEBFResult aResult) = 0;
    virtual void NotifyAsyncTaskCompleted(
        const std::string& aName,
        const IEBFAsyncTaskEvent& aCompletedEvent) = 0;
    virtual void NotifyThreadRun() = 0;
    virtual void NotifyThreadFree() = 0;
};

}  // namespace ebf

#endif /* IEBFFRAMEWORKINTERNAL_HPP_ */
