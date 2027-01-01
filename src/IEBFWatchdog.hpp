/*****************************************************************************
 * IEBFWatchdog.hpp - Internal watchdog interface
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#ifndef IEBFWATCHDOG_HPP_
#define IEBFWATCHDOG_HPP_

#include <functional>
#include <string>
#include <thread>

#include "EBFGeneral.hpp"
#include "CEBFPlatformDependent.hpp"

namespace ebf {

typedef std::function<EEBFResult()> WatchdogKillHandler;

class IEBFrameworkInternal;

/*
 * Watchdog operations exposed through the framework facade. This interface
 * deliberately avoids returning the concrete CEBFWatchdog object.
 */
class IEBFWatchdog {
protected:
    explicit IEBFWatchdog(IEBFrameworkInternal& aEBF) : mEBF(aEBF) {}

public:
    static IEBFWatchdog* Create(IEBFrameworkInternal& aEBF);
    IEBFWatchdog(const IEBFWatchdog&) = delete;
    IEBFWatchdog(IEBFWatchdog&&) = delete;
    IEBFWatchdog& operator=(const IEBFWatchdog&) = delete;
    IEBFWatchdog& operator=(IEBFWatchdog&&) = delete;
    virtual ~IEBFWatchdog() = default;

    virtual EEBFResult Watch(const std::string& aName, uint32_t aTimeoutMs,
                            const WatchdogKillHandler& aKillHandler =
                                WatchdogKillHandler()) = 0;
    virtual EEBFResult CoolDown(NativeThreadHandle aThread) = 0;
    virtual EEBFResult CoolDown(const std::string& aName) = 0;
    virtual void NotifyWatchdogTimerExpired(const std::string& aName) = 0;
    virtual void NotifyWatchdogDone(const std::string& aName) = 0;

protected:
    virtual EEBFResult init() = 0;

protected:
    IEBFrameworkInternal& mEBF;
};

}  // namespace ebf

#endif /* IEBFWATCHDOG_HPP_ */
