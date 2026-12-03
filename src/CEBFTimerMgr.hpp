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
#include <mutex>
#include <thread>
#include <vector>

#include "EBFGeneral.hpp"

#include "CEBFTimer.hpp"

class IEBFramework;
class IEBFTimerEventConsumer;

class CEBFTimerMgr {
public:
    explicit CEBFTimerMgr(IEBFramework& aParent);
    virtual ~CEBFTimerMgr();

    EEBFResult Init();
    EEBFResult StartTimer(const char* aName, uint32_t aTimeoutMs,
                          uint32_t aRepeat, IEBFTimerEventConsumer* aConsumer);
    EEBFResult StopTimer(const char* aName);
    EEBFResult StopTimer(IEBFTimerEventConsumer* aConsumer);

protected:
    CEBFTimerMgr(CEBFTimerMgr const&);
    CEBFTimerMgr& operator=(CEBFTimerMgr const&) = delete;

    enum ETMState {
        ETMStateNotInitialized = 0,
        ETMStateIdle,
        ETMStateChecking,
        ETMStateActive,
        ETMStateClosing,
        ETMStateMax
    };

    static void exec(CEBFTimerMgr* aThis);

    void checkAndStartIfAny();
    void checkAndSendEvent();

protected:
    IEBFramework& mEBF;
    std::atomic<ETMState> mState;
    static char const* StrETMState[];
    std::vector<CEBFTimer> mTimerVector;
    std::thread* mThread;
    std::mutex mVectorMutex;
    std::mutex mMutex;
    std::condition_variable mCondVar;
};

#endif /* EBF_SRC_CEBFTIMERMGR_HPP_ */
