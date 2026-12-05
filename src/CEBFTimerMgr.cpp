/*****************************************************************************
 * CEBFTimerMgr.cpp - EBF Timers management implementation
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

#include <time.h>
#include <algorithm>
#include <chrono>

#include "CEBFLogger.hpp"
#include "CEBFServiceEvent.hpp"
#include "CEBFTimerMgr.hpp"
#include "IEBFramework.hpp"

#define CUT_EPOCH_YEAR 1900

using namespace std;

CEBFTimerMgr::CEBFTimerMgr(IEBFramework& aEBF)
    : mEBF(aEBF), mQuit(false) {
    EBF_TRACE_FUNC();
}

CEBFTimerMgr::~CEBFTimerMgr() {
    EBF_TRACE_FUNC();
    if (mThread) {
        mQuit = true;
        notify();
        mThread->join();
    }
}

EEBFResult CEBFTimerMgr::Init() {
    EEBFResult ret = EEBFResOk;

    if (!mQuit) {
        assert(!mThread);
        mThread = make_shared<thread>(CEBFTimerMgr::exec, this);

        if (mThread) {
            EBF_LOG_INFO_NA("Successfully initialized");
        } else {
            ret = EEBFResNoMemory;
            EBF_LOG_ERROR_NA("Cannot init CEBFTimerMgr: no memory!");
        }
    } else {
        ret = EEBFResInvalidState;
        EBF_LOG_ERROR_NA("Already initialized!");
    }

    return ret;
}

EEBFResult CEBFTimerMgr::StartTimer(const char* aName, uint32_t aTimeoutMs,
                                    uint32_t aRepeat,
                                    IEBFTimerEventConsumer* aConsumer) {
    EEBFResult ret = EEBFResOk;

    {
        lock_guard<mutex> lock(mTimerListMtx);
        (void)lock;

        EBF_LOG_DEBUG(
            "Starting timer %s (consumer %p), timeout: %d ms, repeat: %d",
            aName, aConsumer, aTimeoutMs, aRepeat);

        if (find_if(mTimerList.cbegin(), mTimerList.cend(),
                    [&](const CEBFTimer& aTimer) {
                        return CEBFTimer::IsEqual(aTimer, aName, aConsumer);
                    }) != mTimerList.cend()) {
            ret = EEBFResAlreadyExists;
            EBF_LOG_WARNING("%s timer (consumer %p) already exists!", aName,
                            aConsumer);
        } else {
            auto endTime = chrono::system_clock::now() +
                           chrono::microseconds(aTimeoutMs);
            auto it = mTimerList.cbegin();

            for (; it != mTimerList.cend(); ++it) {
                if (it->EndTime() > endTime) {
                    break;
                }
            }
            // Ok for both cbegin() of empty list and for cend() if the later timer not found
            mTimerList.insert(it, {aName, aTimeoutMs, aRepeat, aConsumer});
            EBF_LOG_INFO("%s: %s timer (consumer %p) started", aName,
                         aConsumer);
        }
    }

    if (EEBFResOk == ret) {
        notify();
    }

    return ret;
}

EEBFResult CEBFTimerMgr::StopTimer(const char* aName) {
    EEBFResult ret = EEBFResNoEntity;

    {
        lock_guard<mutex> lock(mTimerListMtx);
        (void)lock;

        for (auto it = mTimerList.begin(); it != mTimerList.end();) {
            if (it->Name() == aName) {
                EBF_LOG_INFO("Remove %s timer (consumer %p) (stopped)",
                             it->Name(), it->Consumer());
                it = mTimerList.erase(it);
                ret = EEBFResOk;
            } else {
                ++it;
            }
        }
    }

    if (ret != EEBFResOk) {
        EBF_LOG_WARNING("No timer(s) with name %s found!", aName);
    } else {
        notify();
    }

    return ret;
}

void CEBFTimerMgr::notify() {
    lock_guard<mutex> lock(mSleepMtx);
    (void)lock;

    mSleep = true;
    mSleepVar.notify_one();
}
void CEBFTimerMgr::exec(CEBFTimerMgr* aThis) {
    while (!aThis->mQuit) {
        auto sleepForMs = chrono::milliseconds::max();
        auto until = chrono::system_clock::now() + sleepForMs;

        aThis->checkAndSendEvent();

        {
            lock_guard<mutex> lock(aThis->mTimerListMtx);
            (void)lock;

            if (!aThis->mTimerList.empty()) {
                sleepForMs = aThis->mTimerList.front().RemainingTime();
                until = aThis->mTimerList.front().EndTime();
            }
        }

        {
            cv_status status = cv_status::no_timeout;
            unique_lock<mutex> lock(aThis->mSleepMtx);

            LOG_DEBUG(aThis->mEBF, EBF_COMPONENT, "Waiting for %d ms",
                      sleepForMs);
            status = aThis->mSleepVar.wait_until(lock, until, [&]{
                return aThis->mSleep;
            });
            LOG_DEBUG(aThis->mEBF, EBF_COMPONENT,
                      "mCondVar.wait_until() completed, "
                      "reason: %s",
                      (cv_status::no_timeout == status) ? "notified"
                                                             : "timeout");
        }
    }
}

void CEBFTimerMgr::checkAndSendEvent() {
    lock_guard<mutex> lock(mTimerListMtx);
    (void)lock;
    chrono::time_point<chrono::system_clock> now(
        chrono::system_clock::now());
    time_t now_tt(chrono::system_clock::to_time_t(now));
    tm* now_tm(localtime(&now_tt));
    bool swapped(false);
    int32_t i = 0;

    for (i = 0; i < (int32_t)mTimerList.size(); ++i) {
        if (mTimerList[i].EndTime() <= now && mTimerList[i].Repeat() > 0) {
            time_t endtime_tt(
                chrono::system_clock::to_time_t(mTimerList[i].EndTime()));
            tm* endtime_tm(localtime(&endtime_tt));

            mEBF.Logger().LogDebug(
                EBF_COMPONENT,
                "CEBFTimerMgr::%s: timer.EndTime is %04d-%02d-%02d "
                "%02d:%02d:%02d, now is "
                "%04d-%02d-%02d %02d:%02d:%02d, send event",
                __FUNCTION__, endtime_tm->tm_year + CUT_EPOCH_YEAR,
                endtime_tm->tm_mon, endtime_tm->tm_mday, endtime_tm->tm_hour,
                endtime_tm->tm_min, endtime_tm->tm_sec,
                now_tm->tm_year + CUT_EPOCH_YEAR, now_tm->tm_mon,
                now_tm->tm_mday, now_tm->tm_hour, now_tm->tm_min,
                now_tm->tm_sec);
            mEBF.SendEvent(CEBFTimerEvent(mTimerList[i].Consumer()));
            mTimerList[i].Complete();
        }
    }

    /* Remove not active timers */
    for (i = ((int32_t)mTimerList.size()) - 1; i >= 0; --i) {
        if (0 == mTimerList[i].Repeat()) {
            mEBF.Logger().LogDebug(
                EBF_COMPONENT, "CEBFTimerMgr::%s: remove %p timer (not active)",
                __FUNCTION__, mTimerList[i].Consumer());
            mTimerList.erase(mTimerList.begin() + i);
        }
    }

    do {
        swapped = false;

        for (i = 0; i < ((int32_t)mTimerList.size()) - 1; ++i) {
            if (mTimerList[i].EndTime() > mTimerList[i + 1].EndTime()) {
                CEBFTimer timer(mTimerList[i]);

                swapped = true;
                mTimerList[i] = mTimerList[i + 1];
                mTimerList[i + 1] = timer;
            }
        }
    } while (swapped);
}
