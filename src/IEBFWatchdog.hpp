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

#include <string>
#include <thread>

#include "IEBFFrameworkInternal.hpp"
#include "IEBFPlatformDependent.hpp"

namespace ebf {

/*
 * Watchdog operations exposed through the framework facade. This interface
 * deliberately avoids returning the concrete CEBFWatchdog object.
 */
class IEBFWatchdog {
public:
    explicit IEBFWatchdog(IEBFFrameworkInternal& aEBF) : mEBF(aEBF) {}
    IEBFWatchdog(const IEBFWatchdog&) = delete;
    IEBFWatchdog(IEBFWatchdog&&) = delete;
    IEBFWatchdog& operator=(const IEBFWatchdog&) = delete;
    IEBFWatchdog& operator=(IEBFWatchdog&&) = delete;
    virtual ~IEBFWatchdog() = default;

    virtual EEBFResult Watch(const std::string& aName,
                             uint32_t aTimeoutMs) {
        return mEBF.Watch(aName, aTimeoutMs);
    }
    virtual EEBFResult CoolDown(NativeThreadHandle aThread) {
        return mEBF.CoolDown(aThread);
    }
    virtual EEBFResult CoolDown(const std::string& aName) {
        return mEBF.CoolDown(aName);
    }
    virtual void NotifyWatchdogTimerExpired(const std::string& aName) {
        mEBF.NotifyWatchdogTimerExpired(aName);
    }
    virtual void NotifyWatchdogDone(const std::string& aName) {
        mEBF.NotifyWatchdogDone(aName);
    }

protected:
    IEBFFrameworkInternal& mEBF;
};

}  // namespace ebf

#endif /* IEBFWATCHDOG_HPP_ */
