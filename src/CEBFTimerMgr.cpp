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
#include "CEBFramework.hpp"
#include "TEBFTimerEvent.hpp"

#define TIMESTAMP_LEN 26

using namespace std;

CEBFTimerMgr::CEBFTimerMgr(CEBFramework& aEBF) : mEBF(aEBF), mQuit(false) {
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
                                    uint32_t aRepeat) {
    EEBFResult ret = EEBFResOk;

    {
        lock_guard<mutex> lock(mTimerListMtx);
        (void)lock;

        EBF_LOG_DEBUG("Starting timer %s, timeout: %d ms, repeat: %d", aName,
                      aTimeoutMs, aRepeat);

        if (find_if(mTimerList.cbegin(), mTimerList.cend(),
                    [&](const CEBFTimer& aTimer) { return aTimer == aName; }) !=
            mTimerList.cend()) {
            ret = EEBFResAlreadyExists;
            EBF_LOG_WARNING("%s timer already exists!", aName);
        } else {
            auto endTime =
                chrono::system_clock::now() + chrono::microseconds(aTimeoutMs);
            auto it = mTimerList.cbegin();

            for (; it != mTimerList.cend(); ++it) {
                if (it->EndTime() > endTime) {
                    break;
                }
            }
            // Ok for both cbegin() of empty list and for cend() if the later timer not found
            mTimerList.insert(it, {aName, aTimeoutMs, aRepeat});
            EBF_LOG_INFO("%s timer started", aName);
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
                EBF_LOG_INFO("Stop & remove %s timer", it->Name().c_str());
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
    aThis->doExec();
}

void CEBFTimerMgr::doExec() {
    while (!mQuit) {
        auto now = chrono::system_clock::now();
        auto until = now + chrono::hours(1);

        checkAndSendEvent();

        {
            lock_guard<mutex> lockTimer(mTimerListMtx);
            (void)lockTimer;

            if (!mTimerList.empty()) {
                until = mTimerList.front().EndTime();
            }
        }

        {
            cv_status status = cv_status::no_timeout;
            unique_lock<mutex> lockSleep(mSleepMtx);

            if (!mSleep || until <= now) {
#ifndef EBF_LOG_TIMER_MGR
                EBF_LOG_DEBUG("Waiting for %d ms",
                              (until > now)
                                  ? chrono::duration_cast<chrono::milliseconds>(
                                        until - now)
                                  : chrono::milliseconds(0));
#endif
                status = mSleepVar.wait_until(lockSleep, until);
#ifndef EBF_LOG_TIMER_MGR
                EBF_LOG_DEBUG(
                    "mSleepVar.wait_until() completed, reason: %s",
                    (cv_status::no_timeout == status) ? "notified" : "timeout");
#else
                (void)status;
#endif
            } else {
#ifndef EBF_LOG_TIMER_MGR
                EBF_LOG_DEBUG_NA("No sleep required");
#endif
            }
            mSleep = false;
        }
    }
}

void CEBFTimerMgr::checkAndSendEvent() {
    list<string> timer2notify;

    {
        auto now = chrono::system_clock::now();
        lock_guard<mutex> lockTimer(mTimerListMtx);
        (void)lockTimer;

        for (auto timer : mTimerList) {
            auto end = timer.EndTime();

            if (end <= now) {
                auto tt = chrono::system_clock::to_time_t(end);
                auto* tm = localtime(&tt);
                auto milliseconds = chrono::duration_cast<chrono::milliseconds>(
                                        end.time_since_epoch()) %
                                    1000;
                char buf[TIMESTAMP_LEN + 1] = {0};

                strftime(buf, TIMESTAMP_LEN, "%d:%m:%Y %H:%M:%S", tm);
                sprintf(buf, "%s:%06d", buf,
                        static_cast<uint16_t>(milliseconds.count()));
                EBF_LOG_INFO("Timer %s expired, end time: %s, notify EBF",
                             timer.Name().c_str(), buf);
                timer.Complete();
                timer2notify.push_back(timer.Name());
            }
        }

        /* Remove not active timers */
        mTimerList.remove_if(
            [](const CEBFTimer& timer) { return !timer.IsActive(); });
    }

    for (const auto& timer : timer2notify) {
        mEBF.NotifyTimerExpired(timer);
    }
}
