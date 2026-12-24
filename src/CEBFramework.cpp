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

#include "CEBFAsyncTaskProcessor.hpp"
#include "CEBFEventProcessor.hpp"
#include "CEBFLogger.hpp"
#include "CEBFServiceEvent.hpp"
#include "CEBFTimerMgr.hpp"
#include "CEBFWatchdog.hpp"
#include "CEBFShutdownThreadRegistration.hpp"
#include "CEBFramework.hpp"
#include "IEBFAsyncTask.hpp"
#include "TEBFAsyncTaskEvent.hpp"

namespace ebf {

using namespace std;
using namespace chrono;

#define MIN_TIME_TO_PROCESS_EVENT 2
#define WAIT_INFINITY UINT32_MAX
#define EBF_MAIN_THREAD_NAME "_EBF:RunThread"

const char* EBF_COMPONENT_NAME = "EBF";

const char* StrEEBFResult[] = {"EEBFResOk",
                               "EEBFResNotSupported",
                               "EEBFResIOError",
                               "EEBFResNetError",
                               "EEBFResBusy",
                               "EEBFResTimeout",
                               "EEBFResInvalidState",
                               "EEBFResInvalidArgument",
                               "EEBFResNoMemory",
                               "EEBFResAccess",
                               "EEBFResNoEntity",
                               "EEBFResPending",
                               "EEBFResAlreadyExists",
                               "EEBFResFatal",
                               "EEBFResLowPriority",
                               "EEBFResUnknown",
                               "EEBFResMax"};
const char* StrEEBFTaskPriority[] = {
    "EEBFTaskPriImmediately", "EEBFTaskPriHigh",       "EEBFTaskPriNormal",
    "EEBFTaskPriLow",         "EEBFTaskPriIfPossible", "EEBFTaskPriMax"};
const char* CEBFramework::StrEFWState[] = {"EFWStateNotInitialized",
                                           "EFWStateIniting",
                                           "EFWStateIdle",
                                           "EFWStateRunnng",
                                           "EFWStatePaused",
                                           "EFWStateClosed",
                                           "EFWStateMax"};

IEBFramework* IEBFramework::Create() {
    return Create(EBF_MAINLOOP_TIMEOUT_INFINITE, EBF_NO_WATCHDOG,
                  EEBFLogSeverityInfo);
}

IEBFramework* IEBFramework::Create(uint32_t aDefaultMainloopTimeoutMs,
                                   uint32_t aDefaultWatchdogTimeoutMs,
                                   EEBFLogSeverity aDefaultSeverity) {
    IEBFramework* ret = new CEBFramework(
        aDefaultMainloopTimeoutMs, aDefaultWatchdogTimeoutMs, aDefaultSeverity);

    try {
        if (ret) {
            auto res = ret->init();

            if (res != EEBFResOk) {
                delete ret;
                ret = nullptr;
            } else {
                LOG_DEBUG_NA(*ret, EBF_COMPONENT_NAME,
                             "EBF created successfully");
            }
        }
    } catch (...) {
        delete ret;
        ret = nullptr;
    }

    return ret;
}

CEBFramework::CEBFramework(uint32_t aDefaultMainloopTimeoutMs,
                           uint32_t aDefaultWatchdogTimeoutMs,
                           EEBFLogSeverity aDefaultSeverity)
    : IEBFFrameworkInternal(aDefaultMainloopTimeoutMs,
                            aDefaultWatchdogTimeoutMs)
    , mState(EFWStateNotInitialized)
    , mDefaultSeverity(aDefaultSeverity) {
    static_assert(
        sizeof(StrEEBFResult) / sizeof(StrEEBFResult[0]) == EEBFResMax + 1,
        "StrEEBFResult & EEBFResult size mismatch");
    static_assert(
        sizeof(StrEEBFTaskPriority) / sizeof(StrEEBFTaskPriority[0]) ==
            EEBFTaskPriMax + 1,
        "StrEEBFTaskPriority & EEBFTaskPriority size mismatch");
    static_assert(
        sizeof(StrEFWState) / sizeof(StrEFWState[0]) == EFWStateMax + 1,
        "StrEFWState & EFWState size mismatch");
}

CEBFramework::~CEBFramework() {
    EBF_TRACE_FUNC();

    /* Complete managed shutdown before owned components begin destruction. */
    if (mServiceProcessor && mServiceProcessor->HasShutdownParticipants() &&
        ShutdownState() != EEBFShutdownStateCompleted) {
        Shutdown(ShutdownPolicy());
    }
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

        mState = EFWStateIniting;
        mLogger = make_shared<CEBFLogger>(mDefaultSeverity);
        ret = mLogger->Init();
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR("Cannot init CEBFLogger, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        EBF_LOG_DEBUG_NA("Initing...");
        mEventProcessor = make_shared<CEBFEventProcessor>(*this);
        ret = mEventProcessor->Init();
        if (ret != EEBFResOk) {
            ret = EEBFResNoMemory;
            EBF_LOG_ERROR("Cannot create CEBFEventProcessor, error: %s!",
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

        mWatchdog = make_shared<CEBFWatchdog>(*this);
        ret = mWatchdog->Init();
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR("Cannot init CEBFWatchdog, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        mAsyncTaskProcessor = make_shared<CEBFAsyncTaskProcessor>(*this);
        ret = mAsyncTaskProcessor->Init();
        if (ret != EEBFResOk) {
            ret = EEBFResNoMemory;
            EBF_LOG_ERROR("Cannot create CEBFAsyncTaskProcessor, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        mServiceProcessor = make_shared<CServiceProcessor>(*this);
        ret = mServiceProcessor->Init();
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR("Cannot init CServiceProcessor, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        /* Register background components for coordinated shutdown. */
        ret = mServiceProcessor->RegisterShutdownParticipant(mTimerMgr.get());
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR(
                "Cannot register CEBFTimerMgr for shutdown, error: %s!",
                StrEEBFResult[(int)ret]);
            break;
        }

        mState = EFWStateIdle;
        EBF_LOG_DEBUG_NA("Successfully initied");

    } while (0);

    return ret;
}

bool CEBFramework::NothingToDo() const {
    bool ret = true;

    if (mState != EFWStateNotInitialized) {
        ret = mEventProcessor->NothingToDo();
    }

    return ret;
}

/* Processor-interface forwarding keeps concrete event processor private. */
void CEBFramework::Tick() {
    mEventProcessor->Tick();
}

bool CEBFramework::IsEventProcessingInProgress() const {
    return mEventProcessor->IsEventProcessingInProgress();
}

/* Expose the event queue state without exposing the concrete processor. */
bool CEBFramework::IsEventQueueEmpty() const {
    return !mEventProcessor || mEventProcessor->NothingToDo();
}

EEBFResult CEBFramework::Run() {
    return Run(mDefaultMainloopTimeoutMs);
}

EEBFResult CEBFramework::Run(uint32_t aMainloopTimeoutMs) {
    CEBFShutdownThreadRegistration threadRegistration(*this);
    auto startTime = steady_clock::now();
    EEBFResult ret = threadRegistration.Result();
    bool exit = false;

    if (ret != EEBFResOk) {
        EBF_LOG_ERROR_NA("Cannot register Run() thread for shutdown tracking");
    } else if (ShutdownState() == EEBFShutdownStateCompleted) {
        EBF_LOG_ERROR_NA("Run() cannot be called after shutdown completed");
        ret = EEBFResInvalidState;
    } else if (EFWStateNotInitialized == mState || EFWStateIniting == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        while (!exit) {
            bool ok2process = false;

            /* The state can be changed outside */
            if (EFWStateClosed == mState || EFWStatePaused == mState) {
                EBF_LOG_INFO("State is %s, exit", StrEFWState[(int)mState]);
                break;
            }

            // Process the queued events (if any)
            // either within mMainloopTimeoutMs time slot or
            // single event only for EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN
            mState = EFWStateRunnng;
            switch (aMainloopTimeoutMs) {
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
                    ok2process =
                        getRemainingTime(aMainloopTimeoutMs, startTime) > 0;
                } break;
            }

            if (ok2process) {
                /* Process the queued event */
                callWatched([this]() { mEventProcessor->Tick(); });
            }

            // Sleep as nothing to do
            if (mEventProcessor->NothingToDo()) {
                exit = sleepThenExit(aMainloopTimeoutMs, startTime);
            }

            if (EFWStateRunnng == mState) {
                mState = EFWStateIdle;
            }
        }
    }

    /*
     * Shutdown runs only after the event loop has left its event handler.
     * This preserves the existing Abort semantics and avoids starting the
     * coordinated shutdown from inside the service-event callback.
     */
    /*
     * Do not complete an empty coordinator: a later destructor-triggered
     * shutdown must still be able to escalate the active policy once its
     * participants have been registered.
     */
    if (mState == EFWStateClosed && mServiceProcessor &&
        mServiceProcessor->HasShutdownParticipants() &&
        ShutdownState() != EEBFShutdownStateCompleted) {
        EEBFResult shutdownResult = Shutdown(EBF_SF_NONE);
        if (ret == EEBFResOk) {
            ret = shutdownResult;
        }
    }

    return ret;
}

EEBFResult CEBFramework::Pause() {
    EEBFResult ret = EEBFResOk;
    EFWState old_state(mState);

    if (EFWStateNotInitialized == mState || EFWStateIniting == mState) {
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

        if (old_state != mState) {
            EBF_LOG_INFO("State %s => %s, result: %s",
                         StrEFWState[(int)old_state], StrEFWState[(int)mState],
                         StrEEBFResult[(int)ret]);
        }
    }

    return ret;
}

EEBFResult CEBFramework::Resume() {
    EEBFResult ret = EEBFResOk;
    EFWState old_state(mState);

    if (EFWStateNotInitialized == mState || EFWStateIniting == mState) {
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

        if (old_state != mState) {
            EBF_LOG_INFO("State %s => %s, result: %s",
                         StrEFWState[(int)old_state], StrEFWState[(int)mState],
                         StrEEBFResult[(int)ret]);
        }
    }

    return ret;
}

EEBFResult CEBFramework::Abort() {
    EEBFResult ret = EEBFResOk;
    EFWState old_state(mState);

    if (EFWStateNotInitialized == mState || EFWStateIniting == mState) {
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

        if (old_state != mState) {
            EBF_LOG_INFO("State %s => %s, result: %s",
                         StrEFWState[(int)old_state], StrEFWState[(int)mState],
                         StrEEBFResult[(int)ret]);
        }
    }

    return ret;
}

EEBFResult CEBFramework::Exit() {
    EEBFResult ret = EEBFResOk;
    EFWState old_state(mState);

    if (EFWStateNotInitialized == mState || EFWStateIniting == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        if (EFWStateIdle == mState || EFWStateRunnng == mState ||
            EFWStatePaused == mState) {
            EBF_LOG_INFO_NA("Closing EBF requiest received");
            SendEvent(EEBFServiceEventCmdExit);
        } else {
            ret = EEBFResInvalidState;
        }

        if (old_state != mState) {
            EBF_LOG_INFO("State %s => %s, result: %s",
                         StrEFWState[(int)old_state], StrEFWState[(int)mState],
                         StrEEBFResult[(int)ret]);
        }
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

void CEBFramework::SendEvent(EEBFServiceEvent aCommand) {
    SendEvent(CEBFServiceEvent{aCommand});
}

EEBFResult CEBFramework::StartTimer(const char* aName, uint32_t aTimeoutMs,
                                    int32_t aRepeat) {
    EEBFResult ret = EEBFResOk;

    if (EFWStateNotInitialized == mState || EFWStateIniting == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        ret = mTimerMgr->StartTimer(aName, aTimeoutMs, aRepeat);
    }

    return ret;
}

EEBFResult CEBFramework::RestartTimer(const char* aName, uint32_t aTimeoutMs,
                                      int32_t aRepeat) {
    EEBFResult ret = EEBFResOk;

    if (EFWStateNotInitialized == mState || EFWStateIniting == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        ret = mTimerMgr->RestartTimer(aName, aTimeoutMs, aRepeat);
    }

    return ret;
}

bool CEBFramework::IsTimerActive(const char* aName) const {
    bool ret = false;

    if (EFWStateNotInitialized == mState || EFWStateIniting == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
    } else {
        ret = mTimerMgr->IsTimerActive(aName);
    }

    return ret;
}

EEBFResult CEBFramework::StopTimer(const char* aName) {
    EEBFResult ret = EEBFResOk;

    if (EFWStateNotInitialized == mState || EFWStateIniting == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else {
        ret = mTimerMgr->StopTimer(aName);
    }

    return ret;
}

EEBFResult CEBFramework::ExecAsyncTask(const IEBFAsyncTask& aTask) {
    return ExecAsyncTask(aTask.Clone());
}

EEBFResult CEBFramework::ExecAsyncTask(
    const std::shared_ptr<IEBFAsyncTask>& aTask) {
    EEBFResult ret = EEBFResOk;

    if (EFWStateNotInitialized == mState || EFWStateIniting == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
        ret = EEBFResInvalidState;
    } else if (!aTask) {
        ret = EEBFResInvalidArgument;
    } else {
        ret = mAsyncTaskProcessor->ExecAsyncTask(aTask);
    }

    return ret;
}

void CEBFramework::NotifyTimerStarted(
    const string& aName, const steady_clock::time_point& aEndTime) {
    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
    } else {
        auto systemEnd =
            system_clock::now() + duration_cast<system_clock::duration>(
                                      aEndTime - steady_clock::now());

        SendEvent(CEBFTimerStartedEvent(aName, systemEnd));
    }
}

void CEBFramework::NotifyTimerExpired(
    const string& aName, const steady_clock::time_point& aEndTime) {
    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
    } else {
        auto systemEnd =
            system_clock::now() + duration_cast<system_clock::duration>(
                                      aEndTime - steady_clock::now());

#ifdef EBF_CALL_WATCHDOG_DIRECTLY
        NotifyWatchdogTimerExpired(aName);
#else
        SendEvent(CEBFWDTimerExpiredEvent(aName, systemEnd));
#endif
        SendEvent(CEBFTimerExpiredEvent(aName, systemEnd));
    }
}

void CEBFramework::NotifyAsyncTaskPending(const std::string& aName,
                                          EEBFResult aResult) {
    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
    } else {
        SendEvent(CEBFAsyncTaskPendingEvent(aName, aResult));
    }
}

void CEBFramework::NotifyAsyncTaskStarted(const std::string& aName,
                                          EEBFResult aResult) {
    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
    } else {
        SendEvent(CEBFAsyncTaskStartedEvent(aName, aResult));
    }
}

void CEBFramework::NotifyAsyncTaskCompleted(
    const std::string&, const IEBFAsyncTaskEvent& aCompletedEvent) {
    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
    } else {
        SendEvent(aCompletedEvent);
    }
}

void CEBFramework::NotifyThreadRun() {
    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
    } else {
        SendEvent(EEBFServiceEventThreadRun);
    }
}

void CEBFramework::NotifyThreadFree() {
    if (EFWStateNotInitialized == mState) {
        if (mLogger) {
            EBF_LOG_ERROR("Wrong state: %s!", StrEFWState[(int)mState]);
        }
    } else {
        SendEvent(EEBFServiceEventThreadFree);
    }
}

/*
 * Internal watchdog facade. Keep the concrete watchdog private to the
 * framework and route all component requests through this interface.
 */
EEBFResult CEBFramework::Watch(const std::string& aName, uint32_t aTimeoutMs) {
    return mWatchdog->Watch(aName, aTimeoutMs);
}

EEBFResult CEBFramework::CoolDown(NativeThreadHandle aThread) {
    return mWatchdog->CoolDown(aThread);
}

EEBFResult CEBFramework::CoolDown(const std::string& aName) {
    return mWatchdog->CoolDown(aName);
}

void CEBFramework::NotifyWatchdogTimerExpired(const std::string& aName) {
    mWatchdog->NotifyWatchdogTimerExpired(aName);
}

void CEBFramework::NotifyWatchdogDone(const std::string& aName) {
    mWatchdog->NotifyWatchdogDone(aName);
}

EEBFResult CEBFramework::InitServiceProcessor() {
    return mServiceProcessor ? mServiceProcessor->Init() : EEBFResInvalidState;
}

EEBFResult CEBFramework::RegisterShutdownParticipant(
    IEBFShutdownParticipant* aParticipant) {
    return mServiceProcessor
               ? mServiceProcessor->RegisterShutdownParticipant(aParticipant)
               : EEBFResInvalidState;
}

EEBFResult CEBFramework::RegisterShutdownThread(NativeThreadHandle& aThread) {
    return mServiceProcessor
               ? mServiceProcessor->RegisterShutdownThread(aThread)
               : EEBFResInvalidState;
}

void CEBFramework::UnregisterShutdownThread(NativeThreadHandle aThread) {
    if (mServiceProcessor) {
        mServiceProcessor->UnregisterShutdownThread(aThread);
    } else {
        closeNativeThreadHandle(aThread);
    }
}

bool CEBFramework::IsCurrentThreadRegistered() const {
    return mServiceProcessor && mServiceProcessor->IsCurrentThreadRegistered();
}

bool CEBFramework::HasShutdownParticipants() const {
    return mServiceProcessor && mServiceProcessor->HasShutdownParticipants();
}

EEBFResult CEBFramework::Shutdown(uint32_t aPolicy) {
    return mServiceProcessor ? mServiceProcessor->Shutdown(aPolicy)
                             : EEBFResInvalidState;
}

EEBFShutdownState CEBFramework::ShutdownState() const {
    return mServiceProcessor ? mServiceProcessor->ShutdownState()
                             : EEBFShutdownStateNone;
}

uint32_t CEBFramework::ShutdownPolicy() const {
    return mServiceProcessor ? mServiceProcessor->ShutdownPolicy()
                             : EBF_SF_NONE;
}

void CEBFramework::EnterUserCallback() {
    lock_guard<mutex> lock(mUserCallbacksMtx);
    ++mActiveUserCallbacks;
}

void CEBFramework::LeaveUserCallback() {
    lock_guard<mutex> lock(mUserCallbacksMtx);
    if (mActiveUserCallbacks > 0) {
        --mActiveUserCallbacks;
    }
    if (mActiveUserCallbacks == 0) {
        mUserCallbacksCnd.notify_all();
    }
}

void CEBFramework::WaitForUserCallbacks() {
    unique_lock<mutex> lock(mUserCallbacksMtx);
    mUserCallbacksCnd.wait(lock,
                           [this]() { return mActiveUserCallbacks == 0; });
}

void CEBFramework::notify() {
    unique_lock<mutex> lock(mSleepMtx);
    (void)lock;

    mSleep = true;
    mSleepCnd.notify_one();
}

void CEBFramework::callWatched(const function<void()>& aLambda) {
    if (aLambda) {
        if (mDefaultMainloopWatchdogTimeoutMs != EBF_NO_WATCHDOG) {
            Watch(EBF_MAIN_THREAD_NAME, mDefaultMainloopWatchdogTimeoutMs);
        }
        aLambda();
        if (mDefaultMainloopWatchdogTimeoutMs != EBF_NO_WATCHDOG) {
            CoolDown(EBF_MAIN_THREAD_NAME);
        }
    }
}

uint32_t CEBFramework::getRemainingTime(
    uint32_t aMainloopTimeoutMs,
    const steady_clock::time_point& startTime) const {
    auto now(steady_clock::now());
    auto elapsed = duration_cast<milliseconds>(now - startTime).count();
    uint32_t ret =
        (aMainloopTimeoutMs - elapsed < 0) ? 0 : aMainloopTimeoutMs - elapsed;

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

bool CEBFramework::sleepThenExit(uint32_t aMainloopTimeoutMs,
                                 const steady_clock::time_point& aStartTime) {
    bool ret = false;

    if (EBF_MAINLOOP_TIMEOUT_INFINITE == aMainloopTimeoutMs) {
        unique_lock<mutex> lock(mSleepMtx);

        EBF_LOG_TRACE_NA("No more events to process, waiting for condvar");
        mSleepCnd.wait(lock, [this]() { return mSleep; });
        mSleep = false;
        EBF_LOG_TRACE_NA("Condvar notified");
    } else if (EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN == aMainloopTimeoutMs ||
               EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN == aMainloopTimeoutMs) {
        EBF_LOG_TRACE_NA("No sleep required");
    } else {
        auto now(steady_clock::now());
        auto elapsed = duration_cast<milliseconds>(now - aStartTime);

        if (elapsed < milliseconds(aMainloopTimeoutMs)) {
            cv_status status = cv_status::no_timeout;
            unique_lock<mutex> lock(mSleepMtx);
            (void)lock;

            if (!mSleep) {
                EBF_LOG_TRACE("No more events to process, waiting for %d ms",
                              milliseconds(aMainloopTimeoutMs) - elapsed);
                status = mSleepCnd.wait_for(
                    lock, milliseconds(aMainloopTimeoutMs) - elapsed);

                if (cv_status::no_timeout == status) {
                    EBF_LOG_TRACE_NA("Condvar notified");
                } else {
                    ret = true;
                    EBF_LOG_TRACE_NA("mSleepVar.wait_for() completed: timeout");
                }
            } else {
                EBF_LOG_TRACE_NA("No sleep required");
            }
            mSleep = false;
        } else {
            ret = true;
            EBF_LOG_TRACE(
                "No more time: elapsed time: %d ms, main "
                "loop timeout: %d, exit",
                elapsed, aMainloopTimeoutMs);
        }
    }

    return ret;
}

}  // namespace ebf
