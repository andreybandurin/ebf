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
#include <chrono>

#include "CEBFServiceEvent.hpp"
#include "CEBFTimerMgr.hpp"
#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"

#define CUT_EPOCH_YEAR 1900

char const* CEBFTimerMgr::StrETMState[] = {
    "ETMStateNotInitialized", "ETMStateIdle",    "ETMStateChecking",
    "ETMStateActive",         "ETMStateClosing", "ETMStateMax"};

CEBFTimerMgr::CEBFTimerMgr(IEBFramework& aParent)
    : mEBF(aParent), mState(ETMStateNotInitialized), mThread(NULL) {
    mEBF.Logger().LogInfo(EBF_COMPONENT, "CEBFTimerMgr::%s", __FUNCTION__);
    static_assert(
        sizeof(StrETMState) / sizeof(StrETMState[0]) == ETMStateMax + 1,
        "StrETMState & ETMState size mismatch");
}

CEBFTimerMgr::~CEBFTimerMgr() {

    if (mThread) {
        mState = ETMStateClosing;

        mCondVar.notify_one();
        mThread->join();

        delete mThread;
        mThread = NULL;
    }

    mEBF.Logger().LogInfo(EBF_COMPONENT, "CEBFTimerMgr::%s", __FUNCTION__);
}

EEBFResult CEBFTimerMgr::Init() {
    EEBFResult ret = EEBFResOk;

    if (ETMStateNotInitialized == mState) {
        assert(!mThread);
        mThread = new std::thread(CEBFTimerMgr::exec, this);

        if (mThread) {
            mState = ETMStateIdle;
            mEBF.Logger().LogInfo(EBF_COMPONENT,
                                  "CEBFTimerMgr::%s: successfully initialized",
                                  __FUNCTION__);
        } else {
            ret = EEBFResNoMemory;
            mEBF.Logger().LogError(
                EBF_COMPONENT,
                "CEBFTimerMgr::%s: Cannot init CEBFTimerMgr: no memory!",
                __FUNCTION__);
        }
    } else {
        ret = EEBFResInvalidState;
        mEBF.Logger().LogWarning(EBF_COMPONENT,
                                 "CEBFTimerMgr::%s: wrong state: %s!",
                                 __FUNCTION__, StrETMState[(int)mState]);
    }

    return ret;
}

EEBFResult CEBFTimerMgr::StartTimer(const char* aName, uint32_t aTimeoutMs,
                                    uint32_t aRepeat,
                                    IEBFTimerEventConsumer* aConsumer) {
    EEBFResult ret = EEBFResOk;
    std::lock_guard<std::mutex> lock(mVectorMutex);
    CEBFTimer timer(aName, aTimeoutMs, aRepeat, aConsumer);
    uint32_t i = 0;

    mEBF.Logger().LogDebug(EBF_COMPONENT,
                           "CEBFTimerMgr::%s: timer for %p is to be "
                           "started, timeout: %d ms, repeat: %d",
                           __FUNCTION__, aConsumer, aTimeoutMs, aRepeat);

    for (i = 0; i < mTimerVector.size(); ++i) {
        if (mTimerVector[i] == timer) {
            ret = EEBFResAlreadyExists;
            mEBF.Logger().LogWarning(EBF_COMPONENT,
                                     "CEBFTimerMgr::%s: %p already exists!",
                                     __FUNCTION__, aConsumer);
            break;
        }
    }

    if (EEBFResOk == ret) {
        for (i = 0; i < mTimerVector.size(); ++i) {
            if (mTimerVector[i].EndTime() > timer.EndTime()) {
                break;
            }
        }
    }

    if (EEBFResOk == ret) {
        mTimerVector.insert(mTimerVector.begin() + i, timer);
        mEBF.Logger().LogDebug(EBF_COMPONENT, "CEBFTimerMgr::%s: %p added",
                               __FUNCTION__, aConsumer);
        checkAndStartIfAny();
    }

    return ret;
}

EEBFResult CEBFTimerMgr::StopTimer(const char* aName) {
    EEBFResult ret = EEBFResNoEntity;
    std::lock_guard<std::mutex> lock(mVectorMutex);
}

EEBFResult CEBFTimerMgr::StopTimer(IEBFTimerEventConsumer* aConsumer) {
    EEBFResult ret = EEBFResNoEntity;
    std::lock_guard<std::mutex> lock(mVectorMutex);
    CEBFTimer timer(0, 0, aConsumer);

    for (uint32_t i = 0; i < mTimerVector.size(); ++i) {
        if (mTimerVector[i] == timer) {
            ret = EEBFResOk;

            mTimerVector.erase(mTimerVector.begin() + i);
            mEBF.Logger().LogDebug(
                EBF_COMPONENT, "CEBFTimerMgr::%s: remove %p timer (stopped)",
                __FUNCTION__, aConsumer);
            break;
        }
    }

    if (ret != EEBFResOk) {
        mEBF.Logger().LogWarning(EBF_COMPONENT,
                                 "CEBFTimerMgr::%s: %p not found!",
                                 __FUNCTION__, aConsumer);
    }

    return ret;
}

void CEBFTimerMgr::exec(CEBFTimerMgr* aThis) {
    while (aThis->mState != ETMStateClosing) {
        std::chrono::time_point<std::chrono::system_clock> now(
            std::chrono::system_clock::now());
        std::time_t now_tt(std::chrono::system_clock::to_time_t(now));
        tm* now_tm(localtime(&now_tt));
        ETMState old(aThis->mState);
        int32_t size = 0;
        CEBFTimer timer;

        aThis->mVectorMutex.lock();
        size = aThis->mTimerVector.size();

        if (size > 0) {
            timer = aThis->mTimerVector[0];
        }

        aThis->mVectorMutex.unlock();

        aThis->mEBF.Logger().LogDebug(
            EBF_COMPONENT, "CEBFTimerMgr::%s: state: %s, size: %d",
            __FUNCTION__, StrETMState[(int)aThis->mState], size);

        switch (aThis->mState.load()) {
            case ETMStateNotInitialized:
                aThis->mState = (ETMStateClosing == aThis->mState)
                                    ? ETMStateClosing
                                    : ETMStateIdle;
                break;

            case ETMStateIdle: {
                std::unique_lock<std::mutex> lock(aThis->mMutex);

                aThis->mCondVar.wait(lock);
                aThis->mState = (ETMStateClosing == aThis->mState)
                                    ? ETMStateClosing
                                    : ETMStateChecking;
            } break;

            case ETMStateChecking:
                aThis->mState = (ETMStateClosing == aThis->mState)
                                    ? ETMStateClosing
                                : (size > 0) ? ETMStateActive
                                             : ETMStateIdle;
                break;

            case ETMStateActive: {
                std::unique_lock<std::mutex> lock(aThis->mMutex);
                std::cv_status status = std::cv_status::no_timeout;

                if (timer.IsEmpty()) {
                    aThis->mEBF.Logger().LogWarning(
                        EBF_COMPONENT,
                        "CEBFTimerMgr::%s: size: %d, but timer.IsEmpty() is "
                        "true!",
                        __FUNCTION__, size);
                } else if (timer.EndTime() <= now) {
                    aThis->checkAndSendEvent();
                } else {
                    std::time_t endtime_tt(
                        std::chrono::system_clock::to_time_t(timer.EndTime()));
                    tm* endtime_tm(localtime(&endtime_tt));

                    aThis->mEBF.Logger().LogDebug(
                        EBF_COMPONENT,
                        "CEBFTimerMgr::%s: start timer from %04d-%02d-%02d "
                        "%02d:%02d:%02d to "
                        "%04d-%02d-%02d %02d:%02d:%02d",
                        __FUNCTION__, now_tm->tm_year + CUT_EPOCH_YEAR,
                        now_tm->tm_mon, now_tm->tm_mday, now_tm->tm_hour,
                        now_tm->tm_min, now_tm->tm_sec,
                        endtime_tm->tm_year + CUT_EPOCH_YEAR,
                        endtime_tm->tm_mon, endtime_tm->tm_mday,
                        endtime_tm->tm_hour, endtime_tm->tm_min,
                        endtime_tm->tm_sec);
                    status = aThis->mCondVar.wait_until(lock, timer.EndTime());
                    aThis->mEBF.Logger().LogDebug(
                        EBF_COMPONENT,
                        "CEBFTimerMgr::%s: mCondVar.wait_until() completed, "
                        "reason: %s",
                        __FUNCTION__,
                        (std::cv_status::no_timeout == status) ? "notified"
                                                               : "timeout");

                    aThis->checkAndSendEvent();
                }

                aThis->mState = (ETMStateClosing == aThis->mState)
                                    ? ETMStateClosing
                                    : ETMStateChecking;
            } break;

            case ETMStateClosing:
            default:
                break;
        };

        aThis->mEBF.Logger().LogDebug(
            EBF_COMPONENT, "CEBFTimerMgr::%s: state %s => %s", __FUNCTION__,
            StrETMState[(int)old], StrETMState[(int)aThis->mState]);
    }
}

void CEBFTimerMgr::checkAndStartIfAny() {
    mState = (ETMStateClosing == mState) ? ETMStateClosing : ETMStateChecking;
    mCondVar.notify_one();
    mEBF.Logger().LogDebug(EBF_COMPONENT, "CEBFTimerMgr::%s", __FUNCTION__);
}

void CEBFTimerMgr::checkAndSendEvent() {
    std::lock_guard<std::mutex> lock(mVectorMutex);
    std::chrono::time_point<std::chrono::system_clock> now(
        std::chrono::system_clock::now());
    std::time_t now_tt(std::chrono::system_clock::to_time_t(now));
    tm* now_tm(localtime(&now_tt));
    bool swapped(false);
    int32_t i = 0;

    for (i = 0; i < (int32_t)mTimerVector.size(); ++i) {
        if (mTimerVector[i].EndTime() <= now && mTimerVector[i].Repeat() > 0) {
            std::time_t endtime_tt(std::chrono::system_clock::to_time_t(
                mTimerVector[i].EndTime()));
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
            mEBF.SendEvent(CEBFTimerEvent(mTimerVector[i].Consumer()));
            mTimerVector[i].Complete();
        }
    }

    /* Remove not active timers */
    for (i = ((int32_t)mTimerVector.size()) - 1; i >= 0; --i) {
        if (0 == mTimerVector[i].Repeat()) {
            mEBF.Logger().LogDebug(
                EBF_COMPONENT, "CEBFTimerMgr::%s: remove %p timer (not active)",
                __FUNCTION__, mTimerVector[i].Consumer());
            mTimerVector.erase(mTimerVector.begin() + i);
        }
    }

    do {
        swapped = false;

        for (i = 0; i < ((int32_t)mTimerVector.size()) - 1; ++i) {
            if (mTimerVector[i].EndTime() > mTimerVector[i + 1].EndTime()) {
                CEBFTimer timer(mTimerVector[i]);

                swapped = true;
                mTimerVector[i] = mTimerVector[i + 1];
                mTimerVector[i + 1] = timer;
            }
        }
    } while (swapped);
}
