/*****************************************************************************
 * CEBFWatchdog.cpp - EBF Watchdog implementation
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

//#include <string.h>
#include <algorithm>
#include <iostream>

#if defined(__unix__)
#include <signal.h>
#include <unistd.h>
#elif defined(_WIN32) || defined(_WIN64)
#include <Processthreadsapi.h>
#endif

#include "CEBFLogger.hpp"
#include "CEBFWatchdog.hpp"
#include "CEBFramework.hpp"

using namespace std;

char const* CEBFWatchdog::StrEWDState[] = {"EWDStateNotInited", "EWDStateIdle",
                                           "EWDStateWatch", "EWDStateClosing",
                                           "EWDStateMax"};

#ifdef __unix__
native_handle_type CEBFWatcher::getNativeHandle() {
    return pthread_self();
}

void CEBFWatcher::killWatchedThread() {
    struct sigaction actions;

    memset(&actions, 0, sizeof(actions));
    sigemptyset(&(actions.sa_mask));
    actions.sa_flags = 0;
    actions.sa_handler = thread_exit_handler;
    sigaction(SIGUSR1, &actions, NULL);

    pthread_kill(mWatchedThread, SIGUSR1);
    pthread_detach(mWatchedThread);
}

static void thread_exit_handler(int) {
    pthread_exit(0);
}
#elif defined(_WIN32) || defined(_WIN64)
native_handle_type CEBFWatcher::getNativeHandle() {
    return (native_handle_type)(intptr_t)GetThreadId(mWatchedThread);
}

void CEBFWatcher::killWatchedThread() {
    TerminateThread(mWatchedThread, 0);
}
#else
#error "Unsupported operating system"
#endif

#ifdef CALL_WATCHDOG_DIRECTLY
void CEBFWatcher::HandleEvent(const CEBFWDTimerExpiredEvent& aEvent) {
    if (aEvent.Name() == mName) {
        mWatchdog.HandleTimerExpired(mName);
    }
}
#endif

CEBFWatchdog::CEBFWatchdog(CEBFramework& aEBF, uint32_t aDefaultTimeoutMs)
    : mEBF(aEBF)
    , mState(EWDStateNotInited)
    , mDefaultTimeoutMs(aDefaultTimeoutMs)
    , mTimeoutMs(aDefaultTimeoutMs)
    , mSpuriousWakeup(true)
    , mStarted(false)
    ,
#ifdef EBF_DO_NOT_KILL_MAIN_THREAD
    mWorkThread(nullptr)
    , mWorkSpuriousWakeup(true)
    ,
#endif
#ifdef EBF_DO_NOT_KILL_MAIN_THREAD
#endif
    mIgnoreLogged(false) {
    EBF_TRACE_FUNC();
    static_assert(
        sizeof(StrEWDState) / sizeof(StrEWDState[0]) == EWDStateMax + 1,
        "StrEWDState & EWDState size mismatch");
}

static void thread_exit_handler(int sig);

CEBFWatchdog::~CEBFWatchdog() {
    if (mWatchThread) {

        mState = EWDStateClosing;

        mSpuriousWakeup = false;
        mCondVar.notify_one();
        mWatchThread->join();
    }

    EBF_TRACE_FUNC();
}

EEBFResult CEBFWatchdog::Init() {
    EEBFResult ret = EEBFResOk;
    EWDState old_state(mState);

    if (EWDStateNotInited == mState) {
        unique_lock<mutex> lock(mStartedVarMtx);

        assert(!mWatchThread);
        mStarted = true;
        EBF_LOG_DEBUG_NA("Trying to init the watchdog...");
        mWatchThread = make_shared(CEBFWatchdog::exec, this);

        if (mWatchThread) {

            while (mStarted) {
                mStartedVar.wait(lock);
            }
            EBF_LOG_DEBUG_NA("Watchdog started!");
        } else {
            ret = EEBFResNoMemory;
            EBF_LOG_ERROR_NA("Cannot create watchdog: no memory!");
        }
    } else {
        ret = EEBFResInvalidState;
        EBF_LOG_WARNING("Wrong state: %s!", StrEWDState[(int)old_state]);
    }

    return ret;
}

EEBFResult CEBFWatchdog::WatchMe() {
    return WatchMe(mDefaultTimeoutMs);
}

EEBFResult CEBFWatchdog::WatchMe(uint32_t aTimeoutMs) {
    EEBFResult ret = EEBFResOk;

    if (EBF_NO_WATCHDOG == aTimeoutMs) {
        mTimeoutMs = aTimeoutMs;

        if (!mIgnoreLogged) {
            EBF_LOG_DEBUG_NA("Timeout is EBF_NO_WATCHDOG, ignore");
            mIgnoreLogged = true;
        }
    } else {
        EWDState old_state(mState);
        lock_guard<mutex> lock(mWatcherMtx);
        (void)lock;

        if (find_if(mWatherList))
            if (EWDStateIdle == mState) {
                unique_lock<mutex> lock(mStartedVarMtx);

                mTimeoutMs = aTimeoutMs;
                mWatchedThread = getNativeHandle();
                EBF_LOG_DEBUG_NA("Trying to start watching...");

                mStarted = true;
                mSpuriousWakeup = false;
                mCondVar.notify_one();

                while (mStarted) {
                    mStartedVar.wait(lock);
                }
            } else {
                ret = EEBFResInvalidState;
                EBF_LOG_WARNING("@rong state: %s!",
                                StrEWDState[(int)old_state]);
            }

        EBF_LOG_DEBUG("State %s => %s, result: %s", StrEWDState[(int)old_state],
                      StrEWDState[(int)mState], StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFWatchdog::CoolDown() {
    EEBFResult ret = EEBFResOk;
    EWDState old_state(mState);

    if (EBF_NO_WATCHDOG == mTimeoutMs) {
        if (!mIgnoreLogged) {
            EBF_LOG_DEBUG_NA("Timeout is EBF_NO_WATCHDOG, ignore");
            mIgnoreLogged = true;
        }
    } else {

        if (EWDStateWatch == mState) {
            unique_lock<mutex> lock(mStartedVarMtx);

            EBF_LOG_DEBUG_NA("Trying to stop watching...");

            mStarted = false;
            mSpuriousWakeup = false;
            mCondVar.notify_one();

            while (!mStarted) {
                mStartedVar.wait(lock);
            }
        } else {
            ret = EEBFResInvalidState;
            EBF_LOG_WARNING(EBF_COMPONENT, "CEBFWatchdog::%s, wrong state: %s!",
                            __FUNCTION__, StrEWDState[(int)old_state]);
        }

        EBF_LOG_DEBUG(EBF_COMPONENT,
                      "CEBFWatchdog::%s, state %s => %s, result: %s",
                      __FUNCTION__, StrEWDState[(int)old_state],
                      StrEWDState[(int)mState], StrEEBFResult[(int)ret]);
    }

    return ret;
}

void CEBFWatchdog::exec(CEBFWatchdog* aThis) {
    do {
        cv_status status = cv_status::no_timeout;

        if (EWDStateNotInited == aThis->mState) {
            LOG_DEBUG(aThis->mEBF, EBF_COMPONENT, "State: %s",
                      StrEWDState[(int)aThis->mState]);
        } else if (EWDStateClosing == aThis->mState) {
            LOG_DEBUG(aThis->mEBF, EBF_COMPONENT, "State: %s",
                      StrEWDState[(int)aThis->mState]);
            break;
        } else if (EWDStateWatch == aThis->mState) {
            uint32_t timeout = aThis->mTimeoutMs;
            unique_lock<mutex> lock(aThis->mCondMutex);

            aThis->mStartTime = chrono::system_clock::now();
            aThis->EBF_LOG_DEBUG(
                EBF_COMPONENT,
                "CEBFWatchdog::%s, state: %s, start waiting for %d ms",
                __FUNCTION__, StrEWDState[(int)aThis->mState], timeout);

            aThis->mStartedVarMtx.lock();
            aThis->mStartedVarMtx.unlock();
            aThis->mSpuriousWakeup = true;
            aThis->mStarted = false;
            aThis->mStartedVar.notify_one();

            while (aThis->mSpuriousWakeup) {
                uint32_t elapsed = 0;

                status = aThis->mCondVar.wait_for(
                    lock, chrono::milliseconds(timeout));
                elapsed = chrono::duration_cast<chrono::milliseconds>(
                              chrono::system_clock::now() - aThis->mStartTime)
                              .count();

                if (timeout <= elapsed) {
                    status = cv_status::timeout;
                } else {
                    timeout -= elapsed;
                }
            }
        } else if (EWDStateIdle == aThis->mState) {
            unique_lock<mutex> lock(aThis->mCondMutex);

            aThis->EBF_LOG_DEBUG(EBF_COMPONENT, "CEBFWatchdog::%s, state: %s",
                                 __FUNCTION__, StrEWDState[(int)aThis->mState]);

            aThis->mStartedVarMtx.lock();
            aThis->mStartedVarMtx.unlock();
            aThis->mSpuriousWakeup = true;
            aThis->mStarted = false;
            aThis->mStartedVar.notify_one();

            while (aThis->mSpuriousWakeup) {
                aThis->mCondVar.wait(lock);
            }
        } else {
            assert(0);
        }

        if (cv_status::no_timeout == status) {
            aThis->handleCondVarNotify();
        } else {
            aThis->handleTimeoutExpired();
        }

    } while (aThis->mState != EWDStateClosing);
}

void CEBFWatchdog::handleTimeoutExpired() {
    if (EWDStateWatch == mState) {
        if (mStartTime != chrono::time_point<chrono::system_clock>()) {
            int32_t elapsed = chrono::duration_cast<chrono::milliseconds>(
                                  chrono::system_clock::now() - mStartTime)
                                  .count();

            EBF_LOG_ERROR(
                EBF_COMPONENT,
                "CEBFWatchdog::%s: timeout expired! Elapsed time: %d ms",
                __FUNCTION__, elapsed);
        } else {
            EBF_LOG_WARNING(EBF_COMPONENT,
                            "CEBFWatchdog::%s, state: %s, timeout "
                            "expired but mStartTime is empty!",
                            __FUNCTION__, StrEWDState[(int)mState]);
        }

        mState = EWDStateIdle;
        killWatchedThread();
    } else if (mState != EWDStateClosing) {
        EBF_LOG_ERROR(EBF_COMPONENT,
                      "CEBFWatchdog::%s, state: %s and timeout expired!",
                      __FUNCTION__, StrEWDState[(int)mState]);

        mState = EWDStateIdle;
    }
}

void CEBFWatchdog::handleCondVarNotify() {
    if (EWDStateNotInited == mState) {
        EBF_LOG_DEBUG(EBF_COMPONENT, "CEBFWatchdog::%s, state: %s",
                      __FUNCTION__, StrEWDState[(int)mState]);
        mState = EWDStateIdle;
    } else if (EWDStateIdle == mState) {
        EBF_LOG_DEBUG(EBF_COMPONENT,
                      "CEBFWatchdog::%s, state: %s => EWDStateWatch",
                      __FUNCTION__, StrEWDState[(int)mState]);
        mState = EWDStateWatch;
    } else if (EWDStateWatch == mState) {
        if (mStartTime != chrono::time_point<chrono::system_clock>()) {
            EBF_LOG_DEBUG(
                EBF_COMPONENT,
                "CEBFWatchdog::%s: operation completed, elapsed time: %d ms, "
                "state: %s => EWDStateIdle",
                __FUNCTION__,
                chrono::duration_cast<chrono::milliseconds>(
                    chrono::system_clock::now() - mStartTime)
                    .count(),
                StrEWDState[(int)mState]);
        } else {
            EBF_LOG_DEBUG(EBF_COMPONENT,
                          "CEBFWatchdog::%s: operation completed, "
                          "state: %s => EWDStateIdle",
                          __FUNCTION__, StrEWDState[(int)mState]);
        }

        mState = EWDStateIdle;
    } else if (EWDStateClosing == mState) {
        EBF_LOG_DEBUG(EBF_COMPONENT, "CEBFWatchdog::%s, state: %s",
                      __FUNCTION__, StrEWDState[(int)mState]);
    } else {
        EBF_LOG_ERROR(EBF_COMPONENT, "CEBFWatchdog::%s, state: %s",
                      __FUNCTION__, StrEWDState[(int)mState]);
        assert(0);
    }
}
