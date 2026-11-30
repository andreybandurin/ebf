/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#include <chrono>
#include <iostream>

#include "CEBFEventProcessor.hpp"
#include "CEBFLogger.hpp"
#include "CEBFServiceEventConsumer.hpp"
#include "CEBFTimerMgr.hpp"
#include "CEBFWatchdog.hpp"
#include "CEBFramework.hpp"

using namespace std;
using namespace std::chrono;

const char* EBF_COMPONENT = "EBF";

const char* StrEEBFResult[] = {"EEBFResOk",           "EEBFResNotSupported",
                               "EEBFResIOError",      "EEBFResNetError",
                               "EEBFResBusy",         "EEBFResTimeout",
                               "EEBFResInvalidState", "EEBFResInvalidArgument",
                               "EEBFResNoMemory",     "EEBFResAccess",
                               "EEBFResNoEntity",     "EEBFResAlreadyExists",
                               "EEBFResFatal",        "EEBFResUnknown",
                               "EEBFResMax"};
const char* CEBFramework::StrEFWState[] = {"EFWStateIdle", "EFWStateRunnng",
                                           "EFWStatePaused", "EFWStateClosed",
                                           "EFWStateMax"};

CEBFramework::CEBFramework(uint32_t aMainloopTimeoutMs,
                           uint32_t aWatchdogTimeoutMs,
                           EEBFLogSeverity aDefaultSeverity)
    : IEBFramework(aMainloopTimeoutMs, aWatchdogTimeoutMs),
      mState(EFWStateIdle),
      mDefaultSeverity(aDefaultSeverity) {
    static_assert(sizeof(StrEEBFResult) / sizeof(StrEEBFResult[0]) ==
                      EEBFResMax + 1,
                  "StrEEBFResult & EEBFResult size mismatch");
    static_assert(
        sizeof(StrEFWState) / sizeof(StrEFWState[0]) == EFWStateMax + 1,
        "StrEFWState & EFWState size mismatch");
}

CEBFramework::~CEBFramework() {}

EEBFResult CEBFramework::init() {
    EEBFResult ret = EEBFResOk;

    do {

        mEventProcessor = make_shared<CEBFEventProcessor>(*this);
        if (!mEventProcessor) {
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

        mLogger = make_shared<CEBFLogger>(mDefaultSeverity);
        ret = mLogger->init();
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR("Cannot init CEBFLogger, error: %s!",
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

    } while (0);

    return ret;
}

void CEBFramework::SendEvent(EEBFServiceCommand command) {
    SendEvent(CEBFServiceEvent(command));
}

EEBFResult CEBFramework::Run() {
    const time_point<system_clock> startTime(system_clock::now());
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
                    if ((milliseconds(mMainloopTimeoutMs) - elapsed <=
                         milliseconds(mWatchdogTimeoutMs))) {
                        EBF_LOG_DEBUG(
                            "Time elapsed: %d ms, remaining: "
                            "%d ms, required: %d "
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
                mWatchdog->WatchMe();
                mEventProcessor->Tick();
                one_event_processed = true;
                mWatchdog->CoolDown();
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
        SendEvent(EEBFServiceCommandExit);
    } else {
        ret = EEBFResInvalidState;
    }

    Logger().LogInfo(EBF_COMPONENT,
                     "CEBFramework::%s, state %s => %s, result: %s",
                     __FUNCTION__, StrEFWState[(int)old_state],
                     StrEFWState[(int)mState], StrEEBFResult[(int)ret]);

    return ret;
}

void CEBFramework::SendEvent(const IEBFEvent& aEvent) {
    mEventProcessor->SendEvent(aEvent);
    mEventCvr.notify_one();
}

EEBFResult CEBFramework::StartTimer(uint32_t aTimeout, uint32_t aRepeat,
                                    IEBFTimerEventConsumer* aConsumer) {
    return mTimerMgr->StartTimer(aTimeout, aRepeat, aConsumer);
}

EEBFResult CEBFramework::StopTimer(IEBFTimerEventConsumer* aConsumer) {
    return mTimerMgr->StopTimer(aConsumer);
}
