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

CEBFramework::~CEBFramework() {}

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

        mEventProcessor = make_shared<CEBFEventProcessor>(*this);
        ret = mEventProcessor->Init();
        if (ret != EEBFResOk) {
            ret = EEBFResNoMemory;
            EBF_LOG_ERROR("Cannot create CEBFEventProcessor, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        mServiceEventConsumer = make_shared<CEBFServiceEventConsumer>(*this);
        ret = SubscribeConsumer(mServiceEventConsumer.get());
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR("Cannot init CEBFServiceEventConsumer, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        mWatchdog = make_shared<CEBFWatchdog>(*this, mWatchdogTimeoutMs);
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

    } while (0);

    return ret;
}

void CEBFramework::SendEvent(EEBFServiceEvent aCommand) {
    SendEvent(CEBFServiceEvent{aCommand});
}

EEBFResult CEBFramework::Run() {
    auto startTime = system_clock::now();
    EEBFResult ret = EEBFResOk;
    bool exit(false);

    while (mState != EFWStateClosed && !exit) {
        bool one_event_processed(false);

        mState = (mState != EFWStatePaused) ? EFWStateRunnng : EFWStatePaused;

        while (mState != EFWStatePaused && mState != EFWStateClosed && !exit &&
               !mEventProcessor->NothingToDo()) {

            switch (mMainloopTimeoutMs) {
                case EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN:
                case EBF_MAINLOOP_TIMEOUT_INFINITE:
                    /* Continue events processing */
                    break;

                case EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN:
                    /* Exit if at least one event has already been processed */
                    exit = one_event_processed;
                    break;

                default: {
                    time_point<system_clock> now(system_clock::now());
                    milliseconds elapsed =
                        duration_cast<milliseconds>(now - startTime);

                    /* Exit if we have no more time to process one more event */
                    if ((milliseconds(mMainloopTimeoutMs) - elapsed >
                         milliseconds(mWatchdogTimeoutMs))) {
                        EBF_LOG_DEBUG(
                            "Time elapsed: %d ms, remaining: "
                            "%d ms, available: %d "
                            "ms; no enough time to process event, exit",
                            elapsed.count(),
                            mMainloopTimeoutMs - elapsed.count(),
                            mWatchdogTimeoutMs);
                        exit = true;
                    } else {
                        EBF_LOG_DEBUG(
                            "Time elapsed: %d ms, remaining: "
                            "%d ms, required: %d ms; process next event",
                            elapsed.count(),
                            mMainloopTimeoutMs - elapsed.count(),
                            mWatchdogTimeoutMs);
                        exit = false;
                    }
                } break;
            } /* switch (mMainloopTimeout) */

            if (!exit) {
                /* Process the queued event */
#ifndef EBF_DO_NOT_KILL_MAIN_THREAD
                mWatchdog->WatchMe(mMainloopTimeoutMs);
#endif
                mEventProcessor->Tick();
                one_event_processed = true;
#ifndef EBF_DO_NOT_KILL_MAIN_THREAD
                mWatchdog->CoolDown();
#endif
                EBF_LOG_DEBUG_NA("Process queued event completed");
            }
        }

        if (!exit && mState != EFWStateClosed) {

            if (EBF_MAINLOOP_TIMEOUT_INFINITE == mMainloopTimeoutMs) {
                unique_lock<mutex> lock(mEventMtx);

                EBF_LOG_DEBUG_NA(
                    "No more events to process, waiting for condvar");
                mEventCvr.wait(lock);
                EBF_LOG_DEBUG_NA("Condvar notified");
            } else if (mMainloopTimeoutMs !=
                           EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN &&
                       mMainloopTimeoutMs !=
                           EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN) {
                time_point<system_clock> now(system_clock::now());
                milliseconds elapsed =
                    duration_cast<milliseconds>(now - startTime);

                if (elapsed < milliseconds(mMainloopTimeoutMs)) {
                    unique_lock<mutex> lock(mEventMtx);
                    (void)lock;

                    EBF_LOG_DEBUG(
                        "No more events to "
                        "process, waiting for: %d ms",
                        milliseconds(mMainloopTimeoutMs) - elapsed);
                    mEventCvr.wait_for(
                        lock, milliseconds(mMainloopTimeoutMs) - elapsed);
                } else {
                    EBF_LOG_DEBUG(
                        "No more events to process, elapsed time: %d ms, exit",
                        elapsed);
                    exit = true;
                }
            }
        }
    }

    if (EFWStateRunnng == mState) {
        mState = EFWStateIdle;
    }

    return ret;
}

EEBFResult CEBFramework::Pause() {
    EEBFResult ret = EEBFResOk;
    EFWState old_state(mState);

    if (EFWStateIdle == mState || EFWStateRunnng == mState) {
        mState = EFWStatePaused;
        mEventCvr.notify_one();
    } else {
        ret = EEBFResInvalidState;
    }

    EBF_LOG_INFO("State %s => %s, result: %s", StrEFWState[(int)old_state],
                 StrEFWState[(int)mState], StrEEBFResult[(int)ret]);

    return ret;
}

EEBFResult CEBFramework::Resume() {
    EEBFResult ret = EEBFResOk;
    EFWState old_state(mState);

    if (EFWStatePaused == mState) {
        mState = EFWStateIdle;
        mEventCvr.notify_one();
    } else {
        ret = EEBFResInvalidState;
    }

    Logger().LogInfo(EBF_COMPONENT,
                     "CEBFramework::%s, state %s => %s, result: %s",
                     __FUNCTION__, StrEFWState[(int)old_state],
                     StrEFWState[(int)mState], StrEEBFResult[(int)ret]);

    return ret;
}

EEBFResult CEBFramework::Abort() {
    EEBFResult ret = EEBFResOk;
    EFWState old_state(mState);

    if (EFWStateIdle == mState || EFWStateRunnng == mState ||
        EFWStatePaused == mState) {
        mState = EFWStateClosed;
        mEventCvr.notify_one();
    } else {
        ret = EEBFResInvalidState;
    }

    Logger().LogInfo(EBF_COMPONENT,
                     "CEBFramework::%s, state %s => %s, result: %s",
                     __FUNCTION__, StrEFWState[(int)old_state],
                     StrEFWState[(int)mState], StrEEBFResult[(int)ret]);

    return ret;
}

EEBFResult CEBFramework::Exit() {
    EEBFResult ret = EEBFResOk;
    EFWState old_state(mState);

    if (EFWStateIdle == mState || EFWStateRunnng == mState ||
        EFWStatePaused == mState) {
        SendEvent(EEBFServiceEventCmdExit);
    } else {
        ret = EEBFResInvalidState;
    }

    Logger().LogInfo(EBF_COMPONENT,
                     "CEBFramework::%s, state %s => %s, result: %s",
                     __FUNCTION__, StrEFWState[(int)old_state],
                     StrEFWState[(int)mState], StrEEBFResult[(int)ret]);

    return ret;
}

EEBFResult CEBFramework::SubscribeConsumer(IEBFEventConsumer* aConsumer) {
    return mEventProcessor->SubscribeConsumer(aConsumer);
}

EEBFResult CEBFramework::UnsubscribeConsumer(IEBFEventConsumer* aConsumer) {
    return mEventProcessor->UnsubscribeConsumer(aConsumer);
}

void CEBFramework::SendEvent(const IEBFEvent& aEvent) {
    mEventProcessor->SendEvent(aEvent);
    mEventCvr.notify_one();
}

EEBFResult CEBFramework::StartTimer(const char* aName, uint32_t aTimeoutMs,
                                    uint32_t aRepeat) {
    return mTimerMgr->StartTimer(aName, aTimeoutMs, aRepeat);
}

EEBFResult CEBFramework::StopTimer(const char* aName) {
    return mTimerMgr->StopTimer(aName);
}

void CEBFramework::NotifyTimerExpired(const std::string& aName) {
#ifdef EBF_CALL_WATCHDOG_DIRECTLY
    mWatchdog->HandleTimerExpired(aName);
#else
    SendEvent(CEBFWDTimerExpiredEvent(aName));
#endif
    SendEvent(CEBFTimerExpiredEvent(aName));
}
