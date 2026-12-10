/*****************************************************************************
 * CEBFFramework.cpp - Event-Based Framework main class implementation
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

#include <chrono>
#include <iostream>

#include "CEBFEventProcessor.hpp"
#include "CEBFLogger.hpp"
#include "CEBFServiceEvent.hpp"
#include "CEBFTimerMgr.hpp"
#include "CEBFWatchdog.hpp"
#include "CEBFramework.hpp"

using namespace std;
using namespace chrono;

#define MIN_TIME_TO_PROCESS_EVENT 2
#define WAIT_INFINITY UINT32_MAX
#define EBF_MAIN_THREAD_NAME "RunThread"

const char* EBF_COMPONENT = "EBF";

const char* StrEEBFResult[] = {"EEBFResOk",           "EEBFResNotSupported",
                               "EEBFResIOError",      "EEBFResNetError",
                               "EEBFResBusy",         "EEBFResTimeout",
                               "EEBFResInvalidState", "EEBFResInvalidArgument",
                               "EEBFResNoMemory",     "EEBFResAccess",
                               "EEBFResNoEntity",     "EEBFResAlreadyExists",
                               "EEBFResFatal",        "EEBFResUnknown",
                               "EEBFResMax"};
const char* CEBFramework::StrEFWState[] = {
    "EFWStateNotInitialized", "EFWStateIdle",   "EFWStateRunnng",
    "EFWStatePaused",         "EFWStateClosed", "EFWStateMax"};

IEBFramework* IEBFramework::Create(uint32_t aMainloopTimeoutMs,
                                   uint32_t aWatchdogTimeoutMs,
                                   EEBFLogSeverity aDefaultSeverity) {
    IEBFramework* ret = new CEBFramework(aMainloopTimeoutMs, aWatchdogTimeoutMs,
                                         aDefaultSeverity);

    try {
        if (ret) {
            auto res = ret->init();

            if (res != EEBFResOk) {
                delete ret;
                ret = nullptr;
            } else {
                LOG_DEBUG_NA(*ret, EBF_COMPONENT, "EBF created successfully");
            }
        }
    } catch (...) {
        delete ret;
        ret = nullptr;
    }

    return ret;
}

CEBFramework::CEBFramework(uint32_t aMainloopTimeoutMs,
                           uint32_t aWatchdogTimeoutMs,
                           EEBFLogSeverity aDefaultSeverity)
    : IEBFramework(aMainloopTimeoutMs, aWatchdogTimeoutMs)
    , mState(EFWStateNotInitialized)
    , mDefaultSeverity(aDefaultSeverity) {
    static_assert(
        sizeof(StrEEBFResult) / sizeof(StrEEBFResult[0]) == EEBFResMax + 1,
        "StrEEBFResult & EEBFResult size mismatch");
    static_assert(
        sizeof(StrEFWState) / sizeof(StrEFWState[0]) == EFWStateMax + 1,
        "StrEFWState & EFWState size mismatch");
}

CEBFramework::~CEBFramework() {
    EBF_TRACE_FUNC();
}

EEBFResult CEBFramework::init() {
    EEBFResult ret = EEBFResOk;

    do {

        if (mState != EFWStateNotInitialized) {
            if (mLogger) {
                EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
            }
            ret = EEBFResInvalidState;
            break;
        }

        mLogger = make_shared<CEBFLogger>(mDefaultSeverity);
        ret = mLogger->Init();
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR("Cannot init CEBFLogger, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }
        mLogger->AddLogChannel(EEBFLogChannelConsole);

        EBF_LOG_DEBUG_NA("Initing...");
        mEventProcessor = make_shared<CEBFEventProcessor>(*this);
        ret = mEventProcessor->Init();
        if (ret != EEBFResOk) {
            ret = EEBFResNoMemory;
            EBF_LOG_ERROR("Cannot create CEBFEventProcessor, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        mServiceEventConsumer = make_shared<CEBFServiceEventConsumer>(*this);
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR("Cannot init CEBFServiceEventConsumer, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        mWatchdog = make_shared<CEBFWatchdog>(*this);
        ret = mWatchdog->Init();
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR("Cannot init CEBFWatchdog, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        mTimerMgr = make_shared<CEBFTimerMgr>(*this);
        ret = mTimerMgr->Init();
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR("Cannot init CEBFTimerMgr, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        mState = EFWStateIdle;
        SubscribeConsumer(mServiceEventConsumer.get());
        EBF_LOG_DEBUG_NA("Successfully initied");

    } while (0);

    return ret;
}

void CEBFramework::SendEvent(EEBFServiceEvent aCommand) {
    SendEvent(CEBFServiceEvent{aCommand});
}

bool CEBFramework::NothingToDo() const {
    bool ret = true;

    if (mState != EFWStateNotInitialized) {
        ret = mEventProcessor->NothingToDo();
    }

    return ret;
}

EEBFResult CEBFramework::Run() {
    auto startTime = steady_clock::now();
    EEBFResult ret = EEBFResOk;
    bool exit = false;

    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        while (!exit) {
            bool ok2process = false;

            /* The state can be changed outside */
            if (EFWStateClosed == mState || EFWStatePaused == mState) {
                break;
            }

            // Process the queued events (if any)
            // either within mMainloopTimeoutMs time slot or
            // single event only for EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN
            mState = EFWStateRunnng;
            switch (mMainloopTimeoutMs) {
                case EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN:
                case EBF_MAINLOOP_TIMEOUT_INFINITE:
                    /* Continue events processing */
                    ok2process = true;
                    break;

                case EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN:
                    /* Exit if at least one event has already been processed */
                    ok2process = mEventProcessor->IsEventProcessingInProgress();
                    break;

                default: {
                    ok2process = getRemainingTime(startTime) > 0;
                } break;
            }

            if (ok2process) {
                /* Process the queued event */
                callWatched([this]() { mEventProcessor->Tick(); });
            }

            // Sleep as nothing to do
            if (mEventProcessor->NothingToDo()) {
                exit = sleepThenExit(startTime);
            }

            if (EFWStateRunnng == mState) {
                mState = EFWStateIdle;
            }
        }
    }

    return ret;
}

EEBFResult CEBFramework::Pause() {
    EEBFResult ret = EEBFResOk;
    EFWState old_state(mState);

    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        if (EFWStateIdle == mState || EFWStateRunnng == mState) {
            mState = EFWStatePaused;
            notify();
        } else {
            ret = EEBFResInvalidState;
        }

        EBF_LOG_INFO("State %s => %s, result: %s", StrEFWState[(int)old_state],
                     StrEFWState[(int)mState], StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFramework::Resume() {
    EEBFResult ret = EEBFResOk;
    EFWState old_state(mState);

    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        if (EFWStatePaused == mState) {
            mState = EFWStateIdle;
            notify();
        } else {
            ret = EEBFResInvalidState;
        }

        EBF_LOG_INFO("State %s => %s, result: %s", StrEFWState[(int)old_state],
                     StrEFWState[(int)mState], StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFramework::Abort() {
    EEBFResult ret = EEBFResOk;
    EFWState old_state(mState);

    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        if (EFWStateIdle == mState || EFWStatePaused == mState ||
            EFWStateRunnng == mState) {
            mState = EFWStateClosed;
            notify();
        } else {
            ret = EEBFResInvalidState;
        }

        EBF_LOG_INFO("State %s => %s, result: %s", StrEFWState[(int)old_state],
                     StrEFWState[(int)mState], StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFramework::Exit() {
    EEBFResult ret = EEBFResOk;
    EFWState old_state(mState);

    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        if (EFWStateIdle == mState || EFWStateRunnng == mState ||
            EFWStatePaused == mState) {
            mState = EFWStateClosed;
            SendEvent(EEBFServiceEventCmdExit);
        } else {
            ret = EEBFResInvalidState;
        }

        EBF_LOG_INFO("State %s => %s, result: %s", StrEFWState[(int)old_state],
                     StrEFWState[(int)mState], StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFramework::SubscribeConsumer(IEBFEventConsumer* aConsumer) {
    EEBFResult ret = EEBFResOk;

    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        ret = mEventProcessor->SubscribeConsumer(aConsumer);
    }

    return ret;
}

EEBFResult CEBFramework::UnsubscribeConsumer(IEBFEventConsumer* aConsumer) {
    EEBFResult ret = EEBFResOk;
    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        ret = mEventProcessor->UnsubscribeConsumer(aConsumer);
    }

    return ret;
}

void CEBFramework::SendEvent(const IEBFEvent& aEvent) {
    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
    } else {
        EBF_TRACE_FUNC();
        mEventProcessor->SendEvent(aEvent);
        notify();
    }
}

EEBFResult CEBFramework::StartTimer(const char* aName, uint32_t aTimeoutMs,
                                    uint32_t aRepeat) {
    EEBFResult ret = EEBFResOk;

    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        ret = mTimerMgr->StartTimer(aName, aTimeoutMs, aRepeat);
    }

    return ret;
}

EEBFResult CEBFramework::StopTimer(const char* aName) {
    EEBFResult ret = EEBFResOk;

    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        ret = mTimerMgr->StopTimer(aName);
    }

    return ret;
}

void CEBFramework::NotifyTimerExpired(const std::string& aName) {
    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
    } else {
#ifdef EBF_CALL_WATCHDOG_DIRECTLY
        mWatchdog->HandleTimerExpired(aName);
#else
        SendEvent(CEBFWDTimerExpiredEvent(aName));
#endif
        SendEvent(CEBFTimerExpiredEvent(aName));
    }
}

void CEBFramework::notify() {
    unique_lock<mutex> lock(mSleepMtx);
    (void)lock;

    mSleep = true;
    mSleepCvr.notify_one();
}

void CEBFramework::callWatched(const function<void()>& aLambda) {
#ifndef EBF_DO_NOT_KILL_MAIN_THREAD
    mWatchdog->WatchMe(EBF_MAIN_THREAD_NAME, mWatchdogTimeoutMs);
#endif
    if (aLambda) {
        aLambda();
    }
#ifndef EBF_DO_NOT_KILL_MAIN_THREAD
    mWatchdog->CoolDown(EBF_MAIN_THREAD_NAME);
#endif
}

uint32_t CEBFramework::getRemainingTime(
    const steady_clock::time_point& startTime) const {
    auto now(steady_clock::now());
    auto elapsed = duration_cast<milliseconds>(now - startTime).count();
    uint32_t ret =
        (mMainloopTimeoutMs - elapsed < 0) ? 0 : mMainloopTimeoutMs - elapsed;

    /* Exit if we have no more time to process one more event */
    if ((ret < MIN_TIME_TO_PROCESS_EVENT)) {
        EBF_LOG_TRACE(
            "Elapsed: %d ms, remaining: "
            "%d ms, required: %d "
            "ms; no enough time to process event, exit",
            elapsed, ret, MIN_TIME_TO_PROCESS_EVENT);
    } else {
        EBF_LOG_TRACE(
            "Elapsed: %d ms, remaining: "
            "%d ms, required: %d ms; process next event",
            elapsed, ret, MIN_TIME_TO_PROCESS_EVENT);
    }

    return ret;
}

bool CEBFramework::sleepThenExit(const steady_clock::time_point& aStartTime) {
    bool ret = false;

    if (EBF_MAINLOOP_TIMEOUT_INFINITE == mMainloopTimeoutMs) {
        unique_lock<mutex> lock(mSleepMtx);

        EBF_LOG_TRACE_NA("No more events to process, waiting for condvar");
        mSleepCvr.wait(lock, [this]() { return mSleep; });
        mSleep = false;
        EBF_LOG_TRACE_NA("Condvar notified");
    } else if (EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN == mMainloopTimeoutMs ||
               EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN == mMainloopTimeoutMs) {
        EBF_LOG_TRACE_NA("No sleep required");
    } else {
        auto now(steady_clock::now());
        auto elapsed = duration_cast<milliseconds>(now - aStartTime);

        if (elapsed < milliseconds(mMainloopTimeoutMs)) {
            cv_status status = cv_status::no_timeout;
            unique_lock<mutex> lock(mSleepMtx);
            (void)lock;

            EBF_LOG_TRACE("No more events to process, waiting for %d ms",
                          milliseconds(mMainloopTimeoutMs) - elapsed);
            if (!mSleep) {
                status = mSleepCvr.wait_for(
                    lock, milliseconds(mMainloopTimeoutMs) - elapsed);
                mSleep = false;
                if (cv_status::no_timeout == status) {
                    EBF_LOG_TRACE_NA("Condvar notified");
                } else {
                    ret = true;
                    EBF_LOG_TRACE_NA("mSleepVar.wait_for() completed: timeout");
                }
            } else {
                EBF_LOG_TRACE_NA("No sleep required");
            }
        } else {
            ret = true;
            EBF_LOG_TRACE(
                "No more time: elapsed time: %d ms, main "
                "loop timeout: %d, exit",
                elapsed, mMainloopTimeoutMs);
        }
    }

    return ret;
}
