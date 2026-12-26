/*****************************************************************************
 * IEBFTimerMgr.hpp - Internal Timer Manager interface
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#ifndef IEBFTIMERMGR_HPP_
#define IEBFTIMERMGR_HPP_

#include "EBFGeneral.hpp"

namespace ebf {

class IEBFrameworkInternal;

/* Timer operations shared by the framework facade and the timer manager. */
class IEBFTimerMgr {
protected:
    explicit IEBFTimerMgr(IEBFrameworkInternal& aEBF) : mEBF(aEBF) {}

public:
    static IEBFTimerMgr* Create(IEBFrameworkInternal& aEBF);
    IEBFTimerMgr(const IEBFTimerMgr&) = delete;
    IEBFTimerMgr(IEBFTimerMgr&&) = delete;
    IEBFTimerMgr& operator=(const IEBFTimerMgr&) = delete;
    IEBFTimerMgr& operator=(IEBFTimerMgr&&) = delete;
    virtual ~IEBFTimerMgr() = default;

    virtual EEBFResult StartTimer(const char* aName, uint32_t aTimeoutMs,
                                  int32_t aRepeat) = 0;
    virtual EEBFResult RestartTimer(const char* aName, uint32_t aTimeoutMs,
                                    int32_t aRepeat) = 0;
    virtual bool IsTimerActive(const char* aName) const = 0;
    virtual EEBFResult StopTimer(const char* aName) = 0;

protected:
    virtual EEBFResult init() = 0;

protected:
    IEBFrameworkInternal& mEBF;
};

}  // namespace ebf

#endif /* IEBFTIMERMGR_HPP_ */
