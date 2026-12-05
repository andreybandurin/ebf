/*****************************************************************************
 * CEBFTimerMgr.cpp - EBF Timers management class declaration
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

#ifndef EBF_SRC_CEBFTIMERMGR_HPP_
#define EBF_SRC_CEBFTIMERMGR_HPP_

#include <atomic>
#include <condition_variable>
#include <list>
#include <mutex>
#include <thread>

#include "EBFGeneral.hpp"

#include "CEBFTimer.hpp"

class IEBFramework;
class IEBFTimerEventConsumer;

class CEBFTimerMgr {
public:
    CEBFTimerMgr(IEBFramework& aEBF);
    virtual ~CEBFTimerMgr();

    CEBFTimerMgr(const CEBFTimerMgr&);
    CEBFTimerMgr(CEBFTimerMgr&&);
    CEBFTimerMgr& operator=(const CEBFTimerMgr&) = delete;
    CEBFTimerMgr& operator=(CEBFTimerMgr&&) = delete;

    EEBFResult Init();
    EEBFResult StartTimer(const char* aName, uint32_t aTimeoutMs,
                          uint32_t aRepeat, IEBFTimerEventConsumer* aConsumer);
    EEBFResult StopTimer(const char* aName);
    EEBFResult StopTimer(IEBFTimerEventConsumer* aConsumer);

protected:
    static void exec(CEBFTimerMgr* aThis);
    void notify();
    void checkAndSendEvent();

protected:
    IEBFramework& mEBF;
    std::atomic_bool mQuit;
    std::shared_ptr<std::thread> mThread;

    std::list<CEBFTimer> mTimerList;
    std::mutex mTimerListMtx;

    std::mutex mSleepMtx;
    std::condition_variable mSleepVar;
    bool mSleep = false;
};

#endif /* EBF_SRC_CEBFTIMERMGR_HPP_ */
