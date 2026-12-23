/*****************************************************************************
 * IFrameworkInternal.hpp - Internal EBF framework interface
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#ifndef IFRAMEWORKINTERNAL_HPP_
#define IFRAMEWORKINTERNAL_HPP_

#include <chrono>
#include <string>
#include <thread>

#include "IEBFramework.hpp"

namespace ebf {


class IEBFAsyncTaskEvent;

/*
 * Internal extension of the public framework API.
 *
 * Components use this interface instead of depending on CEBFramework. The
 * methods below are the narrow set of framework services required by internal
 * processors: notifications, watchdog access and thread lifecycle reporting.
 * This keeps concrete processor classes hidden and avoids downcasts between
 * the framework and its components.
 */
class IFrameworkInternal : public IEBFramework {
protected:
    IFrameworkInternal(uint32_t aDefaultMainloopTimeoutMs,
                       uint32_t aDefaultWatchdogTimeoutMs)
        : IEBFramework(aDefaultMainloopTimeoutMs,
                       aDefaultWatchdogTimeoutMs) {}

public:
    virtual ~IFrameworkInternal() = default;

    /* Timer manager notifications. */
    virtual void NotifyTimerStarted(
        const std::string& aName,
        const std::chrono::steady_clock::time_point& aEndTime) = 0;
    virtual void NotifyTimerExpired(
        const std::string& aName,
        const std::chrono::steady_clock::time_point& aEndTime) = 0;

    /* Async task processor notifications. */
    virtual void NotifyAsyncTaskPending(const std::string& aName,
                                        EEBFResult aResult) = 0;
    virtual void NotifyAsyncTaskStarted(const std::string& aName,
                                        EEBFResult aResult) = 0;
    virtual void NotifyAsyncTaskCompleted(
        const std::string& aName,
        const IEBFAsyncTaskEvent& aCompletedEvent) = 0;
    virtual void NotifyThreadRun() = 0;
    virtual void NotifyThreadFree() = 0;

    /* Watchdog facade. Components never receive the concrete watchdog. */
    virtual EEBFResult Watch(const std::string& aName,
                             uint32_t aTimeoutMs) = 0;
    virtual EEBFResult CoolDown(std::thread::native_handle_type aThread) = 0;
    virtual EEBFResult CoolDown(const std::string& aName) = 0;
    virtual void NotifyWatchdogTimerExpired(const std::string& aName) = 0;
    virtual void NotifyWatchdogDone(const std::string& aName) = 0;
};


} // namespace ebf

#endif /* IFRAMEWORKINTERNAL_HPP_ */
