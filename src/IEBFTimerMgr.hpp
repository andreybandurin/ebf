/*****************************************************************************
 * IEBFTimerMgr.hpp - Internal timer manager interface
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#ifndef IEBFTIMERMGR_HPP_
#define IEBFTIMERMGR_HPP_

#include "IEBFFrameworkInternal.hpp"

namespace ebf {

/* Timer operations shared by the framework facade and the timer manager. */
class IEBFTimerMgr {
public:
    explicit IEBFTimerMgr(IEBFFrameworkInternal& aEBF) : mEBF(aEBF) {}
    IEBFTimerMgr(const IEBFTimerMgr&) = delete;
    IEBFTimerMgr(IEBFTimerMgr&&) = delete;
    IEBFTimerMgr& operator=(const IEBFTimerMgr&) = delete;
    IEBFTimerMgr& operator=(IEBFTimerMgr&&) = delete;
    virtual ~IEBFTimerMgr() = default;

    virtual EEBFResult StartTimer(const char* aName, uint32_t aTimeoutMs,
                                  int32_t aRepeat) {
        return mEBF.StartTimer(aName, aTimeoutMs, aRepeat);
    }
    virtual EEBFResult RestartTimer(const char* aName, uint32_t aTimeoutMs,
                                    int32_t aRepeat) {
        return mEBF.RestartTimer(aName, aTimeoutMs, aRepeat);
    }
    virtual bool IsTimerActive(const char* aName) const {
        return mEBF.IsTimerActive(aName);
    }
    virtual EEBFResult StopTimer(const char* aName) {
        return mEBF.StopTimer(aName);
    }

protected:
    IEBFFrameworkInternal& mEBF;
};

}  // namespace ebf

#endif /* IEBFTIMERMGR_HPP_ */
