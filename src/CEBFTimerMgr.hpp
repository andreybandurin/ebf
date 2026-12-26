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

#include "CEBFTimer.hpp"
#include "EBFGeneral.hpp"
#include "IEBFShutdownParticipant.hpp"
#include "IEBFTimerMgr.hpp"
#include "IEBFrameworkInternal.hpp"

namespace ebf {

class IEBFTimerEventConsumer;

class CEBFTimerMgr : public IEBFTimerMgr, public IEBFShutdownParticipant {
public:
    CEBFTimerMgr(IEBFrameworkInternal& aEBF);
    virtual ~CEBFTimerMgr();

    CEBFTimerMgr(const CEBFTimerMgr&) = delete;
    CEBFTimerMgr(CEBFTimerMgr&&) = delete;
    CEBFTimerMgr& operator=(const CEBFTimerMgr&) = delete;
    CEBFTimerMgr& operator=(CEBFTimerMgr&&) = delete;

    /* IEBFShutdownParticipant */
    EEBFResult PrepareShutdown(uint32_t aPolicy) override;
    EEBFResult StartShutdown() override;
    EEBFResult WaitForShutdownComplete(
        std::shared_ptr<CEBFShutdownWaitContext> aContext) override;
    EEBFResult FinalizeShutdown() override;
    void NotifyOnPolicyChange(uint32_t aNewPolicy) override;
    EEBFResult StartTimer(const char* aName, uint32_t aTimeoutMs,
                          int32_t aRepeat);
    EEBFResult RestartTimer(const char* aName, uint32_t aTimeoutMs,
                            int32_t aRepeat);
    bool IsTimerActive(const char* aName) const override;
    EEBFResult StopTimer(const char* aName);

protected:
    EEBFResult init() override;
    /* Thread function */
    void exec();
    /* Spurious wakeup safe notification */
    void notify();

    void checkAndSendEvent();
    void joinThread();

protected:
    std::atomic_bool mQuit;
    std::atomic_bool mShutdownPrepared;
    std::mutex mShutdownMtx;
    std::shared_ptr<CEBFShutdownWaitContext> mShutdownWaitContext;
    bool mThreadExited = false;
    std::shared_ptr<std::thread> mThread;

    std::list<CEBFTimer> mTimerList;
    mutable std::mutex mTimerListMtx;

    std::mutex mSleepMtx;
    std::condition_variable mSleepCnd;
    bool mSleep = false;
};

}  // namespace ebf

#endif /* EBF_SRC_CEBFTIMERMGR_HPP_ */
