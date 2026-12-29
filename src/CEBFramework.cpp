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

#include "CEBFLogger.hpp"
#include "CEBFShutdownThreadRegistrator.hpp"
#include "CEBFramework.hpp"
#include "IEBFAsyncTask.hpp"
#include "IEBFAsyncTaskProcessor.hpp"
#include "IEBFEventProcessor.hpp"
#include "IEBFServiceProcessor.hpp"
#include "IEBFShutdownParticipant.hpp"
#include "IEBFTimerMgr.hpp"
#include "IEBFWatchdog.hpp"
#include "TEBFAsyncTaskEvent.hpp"
#include "TEBFTimerEvent.hpp"

namespace ebf {

using namespace std;
using namespace chrono;

#define MIN_TIME_TO_PROCESS_EVENT 2
#define WAIT_INFINITY UINT32_MAX
#define EBF_MAIN_THREAD_NAME "_EBF:RunThread"

/*
 * Notify EventProcessor only after the Run thread registration has been
 * released. This is the final framework-component access made by Run().
 */
class CEBFRunThreadExitGuard {
public:
    explicit CEBFRunThreadExitGuard(IEBFEventProcessor* aProcessor)
        : mProcessor(aProcessor), mActive(false) {}

    ~CEBFRunThreadExitGuard() {
        if (mActive && mProcessor) {
            /*
             * Obtain the context first. Signal it only after the EventProcessor
             * member call has returned, so the coordinator cannot destroy the
             * processor while that member function is still on the stack.
             */
            std::shared_ptr<CEBFShutdownWaitContext> waitContext =
                mProcessor->NotifyRunThreadExited();
            if (waitContext) {
                (void)waitContext->SetResult(EEBFResOk);
            }
        }
    }

    void Activate() { mActive = true; }

private:
    IEBFEventProcessor* mProcessor;
    bool mActive;
};

const char* EBF_COMPONENT_NAME = "EBF";

const char* StrEEBFResult[] = {"EEBFResOk",           "EEBFResNotSupported",
                               "EEBFResIOError",      "EEBFResNetError",
                               "EEBFResBusy",         "EEBFResTimeout",
                               "EEBFResInvalidState", "EEBFResInvalidArgument",
                               "EEBFResNoMemory",     "EEBFResAccess",
                               "EEBFResNoEntity",     "EEBFResAlreadyExists",
                               "EEBFResPending",      "EEBFResFatal",
                               "EEBFResLowPriority",  "EEBFResUnknown",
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
    : IEBFrameworkInternal(aDefaultMainloopTimeoutMs, aDefaultWatchdogTimeoutMs)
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

    // Detached AsyncTask callbacks may outlive Shutdown(), but they must not
    // outlive the framework object they reference.
    if (mAsyncTaskProcessor) {
        mAsyncTaskProcessor->WaitForDetachedTasks();
    }
}

bool CEBFramework::NothingToDo() const {
    bool ret = true;

    if (mState != EFWStateNotInitialized) {
        ret = mEventProcessor && mEventProcessor->NothingToDo();
    }

    return ret;
}

EEBFResult CEBFramework::Run() {
    return Run(mDefaultMainloopTimeoutMs);
}

EEBFResult CEBFramework::Run(uint32_t aMainloopTimeoutMs) {
    CEBFRunThreadExitGuard runThreadExitGuard(mEventProcessor.get());
    CEBFShutdownThreadRegistrator threadRegistration(*this);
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
        ret = mEventProcessor->NotifyRunThreadStarted();

        if (ret == EEBFResOk) {
            runThreadExitGuard.Activate();

            while (!exit) {
                /*
                 * Enter the running state only from idle. Pause() and Abort()
                 * may change the state concurrently, so never overwrite them.
                 */
                EFWState state = mState.load();
                if (state == EFWStateIdle) {
                    EFWState expectedState = EFWStateIdle;
                    if (mState.compare_exchange_strong(expectedState,
                                                        EFWStateRunnng)) {
                        state = EFWStateRunnng;
                    } else {
                        state = expectedState;
                    }
                }

                if (state == EFWStateClosed) {
                    EBF_LOG_INFO("State is %s, exit",
                                 StrEFWState[(int)state]);
                    break;
                }

                /*
                 * A paused framework keeps the Run() loop alive but does not
                 * process events. It still follows the normal wait/timeout
                 * handling, even when events are waiting in the queue.
                 */
                if (state != EFWStatePaused &&
                    (EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN ==
                         aMainloopTimeoutMs ||
                     EBF_MAINLOOP_TIMEOUT_INFINITE == aMainloopTimeoutMs ||
                     EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN ==
                         aMainloopTimeoutMs ||
                     getRemainingTime(aMainloopTimeoutMs, startTime) > 0)) {
                    callWatched([this]() { mEventProcessor->Tick(); });
                }

                /*
                 * StartShutdown() closes the framework and wakes a sleeping
                 * Run() call. Check this before querying EventProcessor again:
                 * its shutdown wait may complete as soon as this Run() exits.
                 */
                state = mState.load();
                if (state == EFWStateClosed) {
                    exit = true;
                } else {
                    // Paused mode must wait for Resume(), even with queued events.
                    exit = sleepThenExit(aMainloopTimeoutMs, startTime,
                                         state == EFWStatePaused);
                }

                // Do not overwrite a concurrent Pause() or Abort() transition.
                EFWState expectedState = EFWStateRunnng;
                mState.compare_exchange_strong(expectedState, EFWStateIdle);
            }
        } else {
            EBF_LOG_ERROR("Cannot start Run() thread: %s",
                          StrEEBFResult[(int)ret]);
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
        // Preserve a policy that may already have been requested externally.
        EEBFResult shutdownResult = Shutdown(ShutdownPolicy());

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
        SendEvent(CEBFTimerExpiredEvent(aName, systemEnd));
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
    (void)lock;

    ++mActiveUserCallbacks;
}

void CEBFramework::LeaveUserCallback() {
    lock_guard<mutex> lock(mUserCallbacksMtx);
    (void)lock;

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
        mLogger.reset(IEBFLogger::Create(mDefaultSeverity));
        if (!mLogger) {
            ret = EEBFResNoMemory;
            break;
        }

        EBF_LOG_DEBUG_NA("Initing...");
        mEventProcessor.reset(IEBFEventProcessor::Create(*this));
        if (!mEventProcessor) {
            ret = EEBFResNoMemory;
            EBF_LOG_ERROR("Cannot create CEBFEventProcessor, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        mTimerMgr.reset(IEBFTimerMgr::Create(*this));
        if (!mTimerMgr) {
            ret = EEBFResNoMemory;
            EBF_LOG_ERROR("Cannot init CEBFTimerMgr, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        mWatchdog.reset(IEBFWatchdog::Create(*this));
        if (!mWatchdog) {
            ret = EEBFResNoMemory;
            EBF_LOG_ERROR("Cannot init CEBFWatchdog, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        mAsyncTaskProcessor.reset(IEBFAsyncTaskProcessor::Create(*this));
        if (!mAsyncTaskProcessor) {
            ret = EEBFResNoMemory;
            EBF_LOG_ERROR("Cannot create CEBFAsyncTaskProcessor, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        mServiceProcessor.reset(IEBFServiceProcessor::Create(*this));
        if (!mServiceProcessor) {
            ret = EEBFResNoMemory;
            EBF_LOG_ERROR("Cannot init CServiceProcessor, error: %s!",
                          StrEEBFResult[(int)ret]);
            break;
        }

        /* Register event processing before background event producers. */
        ret = mServiceProcessor->RegisterShutdownParticipant(
            dynamic_pointer_cast<IEBFShutdownParticipant>(mEventProcessor)
                .get());
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR(
                "Cannot register CEBFEventProcessor for shutdown, error: %s!",
                StrEEBFResult[(int)ret]);
            break;
        }

        /* Register background components for coordinated shutdown. */
        ret = mServiceProcessor->RegisterShutdownParticipant(
            dynamic_pointer_cast<IEBFShutdownParticipant>(mTimerMgr).get());
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR(
                "Cannot register CEBFTimerMgr for shutdown, error: %s!",
                StrEEBFResult[(int)ret]);
            break;
        }

        ret = mServiceProcessor->RegisterShutdownParticipant(
            dynamic_pointer_cast<IEBFShutdownParticipant>(mWatchdog).get());
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR(
                "Cannot register CEBFWatchdog for shutdown, error: %s!",
                StrEEBFResult[(int)ret]);
            break;
        }

        ret = mServiceProcessor->RegisterShutdownParticipant(
            dynamic_pointer_cast<IEBFShutdownParticipant>(mAsyncTaskProcessor)
                .get());
        if (ret != EEBFResOk) {
            EBF_LOG_ERROR(
                "Cannot register CEBFAsyncTaskProcessor for shutdown, error: "
                "%s!",
                StrEEBFResult[(int)ret]);
            break;
        }

        mState = EFWStateIdle;
        EBF_LOG_DEBUG_NA("Successfully initied");

    } while (0);

    return ret;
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
    if (ret < MIN_TIME_TO_PROCESS_EVENT) {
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
                                 const steady_clock::time_point& aStartTime,
                                 bool aWaitEvenIfEvents) {
    bool ret = false;
    bool sleep = aWaitEvenIfEvents || NothingToDo();

    if (sleep && EBF_MAINLOOP_TIMEOUT_INFINITE == aMainloopTimeoutMs) {
        unique_lock<mutex> lock(mSleepMtx);

        EBF_LOG_TRACE_NA("No more events to process, waiting for condvar");
        mSleepCnd.wait(lock, [this]() { return mSleep; });
        mSleep = false;
        EBF_LOG_TRACE_NA("Condvar notified");

    } else if (EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN == aMainloopTimeoutMs) {
        ret = sleep;
        EBF_LOG_TRACE_NA("No sleep required");

    } else if (EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN == aMainloopTimeoutMs) {
        ret = !mEventProcessor->IsEventProcessingInProgress();
        EBF_LOG_TRACE_NA("No sleep required");

    } else if (sleep) {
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
