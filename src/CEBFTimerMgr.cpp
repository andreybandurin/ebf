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

#include <cstdio>

#include <time.h>
#include <algorithm>
#include <chrono>

#include "CEBFLogger.hpp"
#include "CEBFTimerMgr.hpp"
#include "IEBFServiceProcessor.hpp"
#include "IEBFTimerEvent.hpp"
#include "IEBFrameworkInternal.hpp"

namespace ebf {

#define TIMESTAMP_LEN (DATA_LEN + 1 + TIME_LEN + 1 + MS_LEN + 1)
#define WINDOWS_SYSTEM_TIMER_GRANULARITY 16

using namespace std;
using namespace chrono;

IEBFTimerMgr* IEBFTimerMgr::Create(IEBFrameworkInternal& aEBF) {
    IEBFTimerMgr* ret = nullptr;

    try {
        ret = new CEBFTimerMgr(aEBF);
        if (ret) {
            auto res = ret->init();

            if (res != EEBFResOk) {
                delete ret;
                ret = nullptr;
            } else {
                LOG_DEBUG_NA(aEBF, EBF_COMPONENT_NAME,
                             "Event Processor created successfully");
            }
        }
    } catch (...) {
        delete ret;
        ret = nullptr;
    }

    return ret;
}

CEBFTimerMgr::CEBFTimerMgr(IEBFrameworkInternal& aEBF)
    : IEBFTimerMgr(aEBF), mQuit(false), mShutdownPrepared(false) {
    EBF_TRACE_FUNC();
}

CEBFTimerMgr::~CEBFTimerMgr() {
    EBF_LOG_TRACE_NA("Closing...");

    if (mThread) {
        mQuit = true;
        notify();

        joinThread();
    }

    EBF_LOG_TRACE_NA("Closed");
}

EEBFResult CEBFTimerMgr::PrepareShutdown(uint32_t) {
    mShutdownPrepared = true;

    return EEBFResOk;
}

EEBFResult CEBFTimerMgr::StartShutdown() {
    {
        lock_guard<mutex> lock(mTimerListMtx);
        (void)lock;

        /* No timer may generate a new event after shutdown has started. */
        mTimerList.clear();
    }

    mQuit = true;
    notify();

    return EEBFResOk;
}

EEBFResult CEBFTimerMgr::WaitForShutdownComplete(
    shared_ptr<CEBFShutdownWaitContext> aContext) {
    EEBFResult ret = EEBFResOk;
    bool threadExited = false;

    if (!aContext) {
        ret = EEBFResInvalidArgument;
    } else {
        {
            lock_guard<mutex> lock(mShutdownMtx);
            (void)lock;

            threadExited = mThreadExited || !mThread;
            if (!threadExited) {
                mShutdownWaitContext = aContext;
            }
        }

        if (threadExited) {
            aContext->SetResult(EEBFResOk);
        }
    }

    return ret;
}

EEBFResult CEBFTimerMgr::FinalizeShutdown() {
    joinThread();

    {
        lock_guard<mutex> lock(mShutdownMtx);
        (void)lock;
        mShutdownWaitContext.reset();
    }

    return EEBFResOk;
}

void CEBFTimerMgr::NotifyOnPolicyChange(uint32_t) {
    /* Timer shutdown has no policy-dependent escalation actions. */
}

EEBFResult CEBFTimerMgr::StartTimer(const char* aName, uint32_t aTimeoutMs,
                                    int32_t aRepeat) {
    EEBFResult ret = EEBFResOk;

    {
        lock_guard<mutex> lock(mTimerListMtx);
        (void)lock;

        EBF_LOG_TRACE("Starting timer %s, timeout: %d ms, repeat: %d", aName,
                      aTimeoutMs, aRepeat);

        if (mShutdownPrepared) {
            ret = EEBFResInvalidState;
        } else if (find_if(mTimerList.cbegin(), mTimerList.cend(),
                           [&](const CEBFTimer& aTimer) {
                               return aTimer == aName;
                           }) != mTimerList.cend()) {
            ret = EEBFResAlreadyExists;
            EBF_LOG_WARNING("%s timer already exists!", aName);
        } else {
            auto endTime = steady_clock::now() + milliseconds(aTimeoutMs);
            auto it = mTimerList.cbegin();

            for (; it != mTimerList.cend(); ++it) {
                if (it->EndTime() > endTime) {
                    break;
                }
            }
            // Ok for both cbegin() of empty list and for cend() if the later
            // timer not found
            mTimerList.insert(it, {aName, aTimeoutMs, aRepeat});
            mEBF.NotifyTimerStarted(aName, endTime);
            EBF_LOG_INFO("%s timer started: timeout: %d ms, repeat: %d", aName,
                         aTimeoutMs, aRepeat);
        }
    }

    if (EEBFResOk == ret) {
        notify();
    }

    return ret;
}

EEBFResult CEBFTimerMgr::RestartTimer(const char* aName, uint32_t aTimeoutMs,
                                      int32_t aRepeat) {
    EEBFResult ret = EEBFResOk;

    {
        lock_guard<mutex> lock(mTimerListMtx);
        auto it =
            find_if(mTimerList.begin(), mTimerList.end(),
                    [&](const CEBFTimer& aTimer) { return aTimer == aName; });
        (void)lock;

        EBF_LOG_TRACE("Restarting timer %s, timeout: %d ms, repeat: %d", aName,
                      aTimeoutMs, aRepeat);

        if (mShutdownPrepared) {
            ret = EEBFResInvalidState;
        } else if (it == mTimerList.end()) {
            ret = EEBFResNoEntity;
            EBF_LOG_WARNING("%s timer not found!", aName);
        } else {
            auto endTime = steady_clock::now() + milliseconds(aTimeoutMs);

            it->Restart(aTimeoutMs, aRepeat);
            /* Sort timers as restarted one can break the original
             * sorted order */
            mTimerList.sort([](const CEBFTimer& item1, const CEBFTimer& item2) {
                return item1.EndTime() <= item2.EndTime();
            });

            mEBF.NotifyTimerStarted(aName, endTime);
            EBF_LOG_INFO("%s timer restarted: timeout: %d ms, repeat: %d",
                         aName, aTimeoutMs, aRepeat);
        }
    }

    if (EEBFResOk == ret) {
        notify();
    }

    return ret;
}

bool CEBFTimerMgr::IsTimerActive(const char* aName) const {
    bool ret = false;
    lock_guard<mutex> lock(mTimerListMtx);
    (void)lock;

    ret = find_if(mTimerList.cbegin(), mTimerList.cend(),
                  [&](const CEBFTimer& timer) {
                      return timer == aName && timer.IsActive();
                  }) != mTimerList.cend();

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

EEBFResult CEBFTimerMgr::init() {
    EEBFResult ret = EEBFResOk;

    if (!mThread && !mQuit && !mShutdownPrepared) {
        EBF_LOG_DEBUG_NA("Initing...");
        mThread = make_shared<thread>([this] { exec(); });

        if (mThread) {
            EBF_LOG_DEBUG_NA("Successfully initied");
            notify();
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

void CEBFTimerMgr::exec() {
    EBF_LOG_DEBUG_NA("Worker thread initied");
    while (!mQuit) {
        auto now = steady_clock::now();
        auto until = now + hours(1);

        /* Check whether are epired timers, complete it, send appropriate events
         * remove not active ones  */
        checkAndSendEvent();

        {
            lock_guard<mutex> lockTimer(mTimerListMtx);
            auto it = find_if(
                mTimerList.cbegin(), mTimerList.cend(),
                [&](const CEBFTimer& aTimer) { return aTimer.IsActive(); });
            (void)lockTimer;

            if (it != mTimerList.cend()) {
                until = it->EndTime();
                EBF_LOG_DEBUG("Active timer found: %s", it->Name().c_str());
            }
        }

        {
            cv_status status = cv_status::no_timeout;
            unique_lock<mutex> lockSleep(mSleepMtx);

            if (!mSleep && until > now) {
                EBF_LOG_TRACE("Waiting for %d ms",
                              duration_cast<milliseconds>(until - now));
                const bool notified = mSleepCnd.wait_for(
                    lockSleep, duration_cast<milliseconds>(until - now),
                    [this]() { return mSleep || mQuit.load(); });
                status = notified ? cv_status::no_timeout : cv_status::timeout;
                EBF_LOG_TRACE(
                    "mSleepCnd.wait_for() completed, reason: %s",
                    (cv_status::no_timeout == status) ? "notified" : "timeout");
            } else {
                EBF_LOG_TRACE_NA("No sleep required");
            }
            mSleep = false;
        }
    }
    EBF_LOG_DEBUG_NA("Worker thread exited");

    shared_ptr<CEBFShutdownWaitContext> waitContext;
    {
        lock_guard<mutex> lock(mShutdownMtx);
        (void)lock;
        mThreadExited = true;
        waitContext = mShutdownWaitContext;
    }

    if (waitContext) {
        waitContext->SetResult(EEBFResOk);
    }
}

void CEBFTimerMgr::notify() {
    lock_guard<mutex> lock(mSleepMtx);
    (void)lock;

    mSleep = true;
    mSleepCnd.notify_one();
}

void CEBFTimerMgr::checkAndSendEvent() {
    list<pair<string, steady_clock::time_point>> timer2notifyStarted;
    list<pair<string, steady_clock::time_point>> timer2notifyExpired;

    {
        auto now = steady_clock::now();
        lock_guard<mutex> lockTimer(mTimerListMtx);
        (void)lockTimer;

        for (auto& timer : mTimerList) {
            if (timer.IsActive()) {
                auto end = timer.EndTime();

                if (end <= now) {
                    auto systemEnd =
                        system_clock::now() +
                        duration_cast<system_clock::duration>(end - now);
                    auto tt = system_clock::to_time_t(systemEnd);
                    tm localTm = {};
#if defined(_WIN32) || defined(_WIN64)
                    localtime_s(&localTm, &tt);
#else
                    localtime_r(&tt, &localTm);
#endif
                    auto ms = duration_cast<milliseconds>(
                                  systemEnd.time_since_epoch()) %
                              1000;
                    char buf[TIMESTAMP_LEN + 1] = {0};

                    strftime(buf, TIMESTAMP_LEN, "%d:%m:%Y %H:%M:%S", &localTm);
                    snprintf(buf + DATA_LEN + 1 + TIME_LEN, MS_LEN + 1,
                             ":%03d", static_cast<unsigned int>(ms.count()));
                    EBF_LOG_INFO("Timer %s expired, end time: %s, notify EBF",
                                 timer.Name().c_str(), buf);
                    timer.Complete();
                    if (timer.IsActive()) {
                        EBF_LOG_INFO(
                            "%s timer restarted: timeout: %d ms, repeat: %d",
                            timer.Name().c_str(), timer.Timeout(),
                            timer.Repeat());
                        timer2notifyStarted.emplace_back(timer.Name(),
                                                         timer.EndTime());
                        /* Sort timers as restarted one can break the original
                         * sorted order */
                        mTimerList.sort(
                            [](const CEBFTimer& item1, const CEBFTimer& item2) {
                                return item1.EndTime() <= item2.EndTime();
                            });
                    }
                    /* Report the deadline that actually expired.
                     * Complete() may already have advanced EndTime() for a
                     * repeating timer, so use the saved deadline instead. */
                    timer2notifyExpired.emplace_back(timer.Name(), end);
                } else {
                    EBF_LOG_TRACE(
                        "Timer %s not expired yet: %d ms to complete",
                        timer.Name().c_str(),
                        duration_cast<milliseconds>(end - now).count());
                }
            }
        }

        /* Remove not active timers */
        mTimerList.remove_if(
            [](CEBFTimer& timer) { return !timer.IsActive(); });
    }

    for (const auto& timer : timer2notifyExpired) {
        mEBF.NotifyTimerExpired(timer.first, timer.second);
    }
    for (const auto& timer : timer2notifyStarted) {
        mEBF.NotifyTimerStarted(timer.first, timer.second);
    }
}

void CEBFTimerMgr::joinThread() {
    if (mThread && mThread->joinable()) {
        mThread->join();
    }
}

}  // namespace ebf
