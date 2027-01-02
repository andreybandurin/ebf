/******************************************************************************
 * CEBFShutdown.cpp - Coordinated shutdown implementation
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
 ******************************************************************************/

#include <algorithm>
#include <chrono>
#include <thread>

#include "CEBFShutdown.hpp"
#include "CEBFPlatformDependent.hpp"
#include "IEBFrameworkInternal.hpp"

namespace ebf {

using namespace std;
using namespace chrono;

static const unsigned int SHUTDOWN_RETRY_COUNT = 3;
static const unsigned int SHUTDOWN_RETRY_DELAY_MS = 100;

static const uint32_t SHUTDOWN_KNOWN_FLAGS =
    EBF_SF_CANCEL_PENDING_ASYNC_TASK | EBF_SF_CANCEL_RUNNING_ASYNC_TASK |
    EBF_SF_CANCEL_RUN_THREAD | EBF_SF_DETACH_CANCELLED_ASYNC_TASK |
    EBF_SF_DETACH_CANCELLED_RUN | EBF_SF_KILL_CANCELLED_ASYNC_TASK |
    EBF_SF_KILL_CANCELLED_RUN;

static uint32_t terminalLevel(uint32_t aPolicy, uint32_t aDetach,
                              uint32_t aKill) {
    uint32_t ret = 0;

    if (aPolicy & aKill) {
        ret = 3;
    } else if (aPolicy & aDetach) {
        ret = 1;
    }

    return ret;
}

static bool isDeferredResult(EEBFResult aResult) {
    return aResult == EEBFResPending || aResult == EEBFResAccess ||
           aResult == EEBFResNetError || aResult == EEBFResIOError;
}

CEBFShutdown::CEBFShutdown(IEBFrameworkInternal& aEBF)
    : mEBF(aEBF)
    , mPolicy(EBF_SF_NONE)
    , mState(EEBFShutdownStateNone)
    , mCoordinatorStarted(false)
    , mRequestPending(false)
    , mCoordinatorExit(false)
    , mShutdownResult(EEBFResPending) {}

CEBFShutdown::~CEBFShutdown() {
    {
        lock_guard<mutex> lock(mCoordinatorMtx);
        (void)lock;

        mCoordinatorExit = true;
        mCoordinatorCnd.notify_all();
    }
    if (mCoordinatorThread.joinable()) {
        mCoordinatorThread.join();
    }
}

EEBFResult CEBFShutdown::RegisterShutdownParticipant(
    IEBFShutdownParticipant* aParticipant) {
    EEBFResult ret = EEBFResOk;

    if (!aParticipant) {
        ret = EEBFResInvalidArgument;
    } else {
        lock_guard<mutex> lock(mRegistryMtx);
        (void)lock;

        if (mState != EEBFShutdownStateNone) {
            ret = EEBFResInvalidState;
        } else if (mParticipants.find(aParticipant) != mParticipants.end()) {
            ret = EEBFResAlreadyExists;
        } else {
            TParticipantInfo info;

            info.mParticipant = aParticipant;
            mParticipants.insert(make_pair(aParticipant, info));
            mParticipantOrder.push_back(aParticipant);
        }
    }

    return ret;
}

/*
 * Register the calling thread for the entire lifetime of Run() or an
 * AsyncTask worker. On Windows the stored handle is an owned duplicate;
 * on POSIX pthread_t is a value and does not require closing.
 */
EEBFResult CEBFShutdown::RegisterShutdownThread(
    const NativeThreadHandle& aThread) {
    EEBFResult ret = EEBFResOk;

    /*
     * The caller initializes the native handle before registration. Keep the
     * supplied value unchanged; the registry owns it until unregistration.
     */
    if (!CEBFPlatformDependent::IsValidNativeThreadHandle(aThread)) {
        ret = EEBFResIOError;
    } else {
        try {
            lock_guard<mutex> lock(mThreadRegistryMtx);
            (void)lock;

            mThreadRegistry.push_back(aThread);
        } catch (...) {
            ret = EEBFResNoMemory;
        }
    }

    return ret;
}

void CEBFShutdown::UnregisterShutdownThread(NativeThreadHandle aThread) {
    lock_guard<mutex> lock(mThreadRegistryMtx);
    (void)lock;

    vector<NativeThreadHandle>::iterator it =
        find_if(mThreadRegistry.begin(), mThreadRegistry.end(),
                [aThread](NativeThreadHandle aRegisteredThread) {
                    return CEBFPlatformDependent::SameNativeThread(aRegisteredThread, aThread);
                });

    if (it != mThreadRegistry.end()) {
        CEBFPlatformDependent::CloseNativeThreadHandle(*it);
        mThreadRegistry.erase(it);
    } else {
        /* Also release the owned handle if registration was already removed. */
        CEBFPlatformDependent::CloseNativeThreadHandle(aThread);
    }
}

bool CEBFShutdown::IsCurrentThreadRegistered() const {
    bool ret = false;
    NativeThreadHandle currentThread = CEBFPlatformDependent::GetCurrentNativeThreadHandle();

    if (CEBFPlatformDependent::IsValidNativeThreadHandle(currentThread)) {
        lock_guard<mutex> lock(mThreadRegistryMtx);
        (void)lock;

        ret = find_if(mThreadRegistry.begin(), mThreadRegistry.end(),
                      [currentThread](NativeThreadHandle aRegisteredThread) {
                          return CEBFPlatformDependent::SameNativeThread(aRegisteredThread,
                                                  currentThread);
                      }) != mThreadRegistry.end();
    }

    CEBFPlatformDependent::CloseNativeThreadHandle(currentThread);
    return ret;
}

EEBFResult CEBFShutdown::Shutdown(uint32_t aPolicy) {
    EEBFResult ret = validatePolicy(aPolicy);
    bool policyChanged = false;
    bool policyWasAlreadyActive = false;
    uint32_t oldPolicy = EBF_SF_NONE;

    if (ret == EEBFResOk) {
        {
            lock_guard<mutex> lock(mPolicyMtx);
            (void)lock;

            policyWasAlreadyActive = mState != EEBFShutdownStateNone;
            oldPolicy = mPolicy;
            if (mState == EEBFShutdownStateCompleted) {
                ret = mShutdownResult.load();
            } else if (mState == EEBFShutdownStateNone) {
                mPolicy = aPolicy;
                mState = EEBFShutdownStatePrepare;
                policyChanged = true;
            } else if (!isPolicyEscalationAllowed(mPolicy, aPolicy)) {
                ret = EEBFResInvalidArgument;
            } else if (mPolicy != aPolicy) {
                mPolicy = aPolicy;
                policyChanged = true;
            }
        }
    }

    if (ret == EEBFResOk) {
        if (policyChanged && policyWasAlreadyActive && oldPolicy != aPolicy) {
            notifyPolicyChange(aPolicy);
        }

        {
            lock_guard<mutex> lock(mCoordinatorMtx);
            (void)lock;

            if (!mCoordinatorStarted) {
                try {
                    mCoordinatorThread =
                        thread(&CEBFShutdown::coordinatorLoop, this);
                    mCoordinatorStarted = true;
                } catch (...) {
                    ret = EEBFResNoMemory;
                }
            }
            if (ret == EEBFResOk && mState != EEBFShutdownStateCompleted) {
                mRequestPending = true;
                mCoordinatorCnd.notify_one();
            }
        }
    }

    if (ret == EEBFResOk && mEBF.IsCurrentThreadRegistered()) {
        ret = EEBFResPending;
    } else if (ret == EEBFResOk) {
        unique_lock<mutex> lock(mCoordinatorMtx);

        mCompletionCnd.wait(
            lock, [this]() { return mState == EEBFShutdownStateCompleted; });
        ret = mShutdownResult.load();
    }
    return ret;
}

void CEBFShutdown::coordinatorLoop() {
    {
        unique_lock<mutex> lock(mCoordinatorMtx);

        mCoordinatorCnd.wait(
            lock, [this]() { return mRequestPending || mCoordinatorExit; });
        if (mCoordinatorExit) {
            return;
        }
        mRequestPending = false;
    }

    EEBFResult result = EEBFResUnknown;
    try {
        result = executeShutdown();
    } catch (...) {
        result = EEBFResUnknown;
    }

    {
        lock_guard<mutex> lock(mCoordinatorMtx);
        (void)lock;

        mShutdownResult = result;
        mState = EEBFShutdownStateCompleted;
        mCompletionCnd.notify_all();
    }
}

EEBFResult CEBFShutdown::executeShutdown() {
    EEBFResult ret = EEBFResOk;
    bool continueShutdown = true;
    EEBFShutdownState currentState = mState.load();

    if (currentState == EEBFShutdownStatePrepare) {
        ret = runSynchronousPhase(EEBFShutdownStatePrepare);
        if (ret != EEBFResOk && !shouldContinueAfterError(ret)) {
            continueShutdown = false;
        } else {
            mState = EEBFShutdownStateStarted;
            currentState = EEBFShutdownStateStarted;
        }
    }

    if (continueShutdown && currentState == EEBFShutdownStateStarted) {
        EEBFResult phaseResult = runSynchronousPhase(EEBFShutdownStateStarted);
        ret = mergeResult(ret, phaseResult);
        if (phaseResult != EEBFResOk &&
            !shouldContinueAfterError(phaseResult)) {
            continueShutdown = false;
        } else {
            mState = EEBFShutdownStateWaitForCompletion;
            currentState = EEBFShutdownStateWaitForCompletion;
        }
    }

    if (continueShutdown &&
        currentState == EEBFShutdownStateWaitForCompletion) {
        /*
         * Participants have now received the Started phase and can request
         * cancellation of active callbacks. Only then is it safe to drain
         * the callback counter; waiting before Started would deadlock when a
         * running AsyncTask requires deferred cancellation.
         */
        mEBF.WaitForUserCallbacks();

        EEBFResult phaseResult = runWaitPhase();
        ret = mergeResult(ret, phaseResult);
        if (phaseResult != EEBFResOk &&
            !shouldContinueAfterError(phaseResult)) {
            continueShutdown = false;
        }
    }

    if (continueShutdown && mState == EEBFShutdownStateWaitForCompletion) {
        EEBFResult phaseResult =
            runSynchronousPhase(EEBFShutdownStateCompleted);

        ret = mergeResult(ret, phaseResult);
        if (phaseResult == EEBFResOk || shouldContinueAfterError(phaseResult)) {
            mState = EEBFShutdownStateCompleted;
        }
    }
    return ret;
}

EEBFShutdownState CEBFShutdown::State() const {
    return mState.load();
}

uint32_t CEBFShutdown::Policy() const {
    uint32_t ret = EBF_SF_NONE;
    lock_guard<mutex> lock(mPolicyMtx);
    (void)lock;

    ret = mPolicy;

    return ret;
}

map<IEBFShutdownParticipant*, CEBFShutdown::CEBFShutdownParticipantInfo>
CEBFShutdown::ParticipantResults() const {
    map<IEBFShutdownParticipant*, CEBFShutdownParticipantInfo> ret;
    lock_guard<mutex> lock(mRegistryMtx);
    (void)lock;

    ret = mParticipants;

    return ret;
}

EEBFResult CEBFShutdown::validatePolicy(uint32_t aPolicy) const {
    EEBFResult ret = EEBFResOk;

    if (aPolicy & ~SHUTDOWN_KNOWN_FLAGS) {
        ret = EEBFResInvalidArgument;
    }

    const uint32_t asyncTerminal =
        aPolicy &
        (EBF_SF_DETACH_CANCELLED_ASYNC_TASK | EBF_SF_KILL_CANCELLED_ASYNC_TASK);
    const uint32_t runTerminal =
        aPolicy & (EBF_SF_DETACH_CANCELLED_RUN | EBF_SF_KILL_CANCELLED_RUN);

    if (ret == EEBFResOk &&
        ((asyncTerminal && (asyncTerminal & (asyncTerminal - 1))) ||
         (runTerminal && (runTerminal & (runTerminal - 1))))) {
        ret = EEBFResInvalidArgument;
    }

    if (ret == EEBFResOk &&
        ((asyncTerminal && !(aPolicy & EBF_SF_CANCEL_RUNNING_ASYNC_TASK)) ||
         (runTerminal && !(aPolicy & EBF_SF_CANCEL_RUN_THREAD)))) {
        ret = EEBFResInvalidArgument;
    }

    return ret;
}

bool CEBFShutdown::isPolicyEscalationAllowed(uint32_t aCurrentPolicy,
                                             uint32_t aNewPolicy) const {
    bool ret = true;
    const uint32_t pendingMask = EBF_SF_CANCEL_PENDING_ASYNC_TASK;
    const uint32_t runningMask =
        EBF_SF_CANCEL_RUNNING_ASYNC_TASK | EBF_SF_CANCEL_RUN_THREAD;

    if ((aCurrentPolicy & pendingMask & ~aNewPolicy) ||
        (aCurrentPolicy & runningMask & ~aNewPolicy)) {
        ret = false;
    }

    if (ret &&
        terminalLevel(aNewPolicy, EBF_SF_DETACH_CANCELLED_ASYNC_TASK,
                      EBF_SF_KILL_CANCELLED_ASYNC_TASK) <
            terminalLevel(aCurrentPolicy, EBF_SF_DETACH_CANCELLED_ASYNC_TASK,
                          EBF_SF_KILL_CANCELLED_ASYNC_TASK)) {
        ret = false;
    }

    if (ret && terminalLevel(aNewPolicy, EBF_SF_DETACH_CANCELLED_RUN,
                             EBF_SF_KILL_CANCELLED_RUN) <
                   terminalLevel(aCurrentPolicy, EBF_SF_DETACH_CANCELLED_RUN,
                                 EBF_SF_KILL_CANCELLED_RUN)) {
        ret = false;
    }

    return ret;
}

bool CEBFShutdown::shouldContinueAfterError(EEBFResult) const {
    return true;
}

EEBFResult CEBFShutdown::normalizeResult(EEBFResult aResult) const {
    EEBFResult ret = aResult;

    if (ret == EEBFResNotSupported) {
        ret = EEBFResOk;
    }

    return ret;
}

EEBFResult CEBFShutdown::mergeResult(EEBFResult aCurrent,
                                     EEBFResult aNext) const {
    EEBFResult ret = aCurrent;

    if (ret == EEBFResOk && aNext != EEBFResOk) {
        ret = aNext;
    }

    return ret;
}

void CEBFShutdown::savePhaseResult(IEBFShutdownParticipant* aParticipant,
                                   EEBFShutdownState aState,
                                   EEBFResult aResult) {
    lock_guard<mutex> lock(mRegistryMtx);
    TParticipantMap::iterator it = mParticipants.find(aParticipant);
    (void)lock;

    if (it != mParticipants.end()) {
        switch (aState) {
            case EEBFShutdownStatePrepare:
                it->second.mPrepareResult = aResult;
                break;
            case EEBFShutdownStateStarted:
                it->second.mStartResult = aResult;
                break;
            case EEBFShutdownStateWaitForCompletion:
                it->second.mWaitResult = aResult;
                break;
            case EEBFShutdownStateCompleted:
                it->second.mFinalizeResult = aResult;
                it->second.mParticipant = nullptr;
                break;
            default:
                break;
        }
    }
}

EEBFResult CEBFShutdown::invokeWithRetry(IEBFShutdownParticipant* aParticipant,
                                         EEBFShutdownState aState) {
    EEBFResult ret = EEBFResUnknown;
    unsigned int attempt = 0;

    while (attempt < SHUTDOWN_RETRY_COUNT) {
        switch (aState) {
            case EEBFShutdownStatePrepare:
                ret = aParticipant->PrepareShutdown(Policy());
                break;
            case EEBFShutdownStateStarted:
                ret = aParticipant->StartShutdown();
                break;
            case EEBFShutdownStateCompleted:
                ret = aParticipant->FinalizeShutdown();
                break;
            default:
                ret = EEBFResInvalidArgument;
                break;
        }

        ret = normalizeResult(ret);
        ++attempt;

        if (ret != EEBFResTimeout && ret != EEBFResBusy) {
            break;
        }

        if (attempt < SHUTDOWN_RETRY_COUNT) {
            this_thread::sleep_for(milliseconds(SHUTDOWN_RETRY_DELAY_MS));
        }
    }

    return ret;
}

EEBFResult CEBFShutdown::runSynchronousPhase(EEBFShutdownState aState) {
    EEBFResult ret = EEBFResOk;
    vector<IEBFShutdownParticipant*> deferred;
    vector<IEBFShutdownParticipant*> participants;

    {
        lock_guard<mutex> lock(mRegistryMtx);
        (void)lock;

        participants = mParticipantOrder;
    }

    for (size_t i = 0; i < participants.size(); ++i) {
        IEBFShutdownParticipant* participant = nullptr;

        {
            lock_guard<mutex> lock(mRegistryMtx);
            (void)lock;
            TParticipantMap::iterator it = mParticipants.find(participants[i]);
            if (it != mParticipants.end()) {
                participant = it->second.mParticipant;
            }
        }

        if (participant) {
            EEBFResult phaseResult = invokeWithRetry(participant, aState);

            if (isDeferredResult(phaseResult)) {
                deferred.push_back(participant);
            } else {
                savePhaseResult(participant, aState, phaseResult);
                ret = mergeResult(ret, phaseResult);
                if (phaseResult != EEBFResOk &&
                    !shouldContinueAfterError(phaseResult)) {
                    break;
                }
            }
        }
    }

    /* Retry transiently unavailable participants after the initial pass. */
    for (size_t i = 0; i < deferred.size() &&
                       (ret == EEBFResOk || shouldContinueAfterError(ret));
         ++i) {
        EEBFResult phaseResult = invokeWithRetry(deferred[i], aState);

        savePhaseResult(deferred[i], aState, phaseResult);
        ret = mergeResult(ret, phaseResult);
        if (phaseResult != EEBFResOk &&
            !shouldContinueAfterError(phaseResult)) {
            break;
        }
    }

    return ret;
}

EEBFResult CEBFShutdown::runWaitPhase() {
    struct TWaitItem {
        IEBFShutdownParticipant* mParticipant;
        shared_ptr<CEBFShutdownWaitContext> mContext;
        EEBFResult mStartResult;
    };

    EEBFResult ret = EEBFResOk;
    vector<TWaitItem> waitItems;
    vector<IEBFShutdownParticipant*> deferred;
    vector<IEBFShutdownParticipant*> participants;

    {
        lock_guard<mutex> lock(mRegistryMtx);
        (void)lock;

        participants = mParticipantOrder;
    }

    /* Start all participant waits before blocking on any one of them. */
    for (size_t i = 0; i < participants.size(); ++i) {
        IEBFShutdownParticipant* participant = nullptr;

        {
            lock_guard<mutex> lock(mRegistryMtx);
            TParticipantMap::iterator it = mParticipants.find(participants[i]);
            (void)lock;

            if (it != mParticipants.end()) {
                participant = it->second.mParticipant;
            }
        }

        if (participant) {
            TWaitItem item{participant, make_shared<CEBFShutdownWaitContext>(),
                           EEBFResUnknown};
            unsigned int attempt = 0;
            EEBFResult rawStartResult = EEBFResUnknown;

            do {
                rawStartResult =
                    participant->WaitForShutdownComplete(item.mContext);
                item.mStartResult = normalizeResult(rawStartResult);
                ++attempt;

                if (item.mStartResult != EEBFResTimeout &&
                    item.mStartResult != EEBFResBusy) {
                    break;
                }

                if (attempt < SHUTDOWN_RETRY_COUNT) {
                    this_thread::sleep_for(
                        milliseconds(SHUTDOWN_RETRY_DELAY_MS));
                }
            } while (attempt < SHUTDOWN_RETRY_COUNT);

            if (rawStartResult == EEBFResNotSupported) {
                savePhaseResult(participant, EEBFShutdownStateWaitForCompletion,
                                EEBFResOk);
            } else if (isDeferredResult(item.mStartResult)) {
                deferred.push_back(participant);
            } else if (item.mStartResult == EEBFResOk) {
                waitItems.push_back(item);
            } else {
                savePhaseResult(participant, EEBFShutdownStateWaitForCompletion,
                                item.mStartResult);
                ret = mergeResult(ret, item.mStartResult);
            }
        }
    }

    /*
     * Retry transiently unavailable participants at the end of the queue.
     * A fresh context is used because the first start attempt was not accepted.
     */
    for (size_t i = 0; i < deferred.size(); ++i) {
        TWaitItem item{deferred[i], make_shared<CEBFShutdownWaitContext>(),
                       EEBFResUnknown};
        unsigned int attempt = 0;
        EEBFResult rawResult = EEBFResUnknown;

        do {
            rawResult =
                item.mParticipant->WaitForShutdownComplete(item.mContext);
            item.mStartResult = rawResult;
            item.mStartResult = normalizeResult(rawResult);
            ++attempt;

            if (item.mStartResult != EEBFResTimeout &&
                item.mStartResult != EEBFResBusy) {
                if (rawResult == EEBFResNotSupported) {
                    item.mStartResult = EEBFResOk;
                }
                break;
            }

            if (attempt < SHUTDOWN_RETRY_COUNT) {
                this_thread::sleep_for(milliseconds(SHUTDOWN_RETRY_DELAY_MS));
            }
        } while (attempt < SHUTDOWN_RETRY_COUNT);

        if (rawResult == EEBFResNotSupported) {
            savePhaseResult(item.mParticipant,
                            EEBFShutdownStateWaitForCompletion, EEBFResOk);
        } else if (item.mStartResult == EEBFResOk) {
            waitItems.push_back(item);
        } else {
            savePhaseResult(item.mParticipant,
                            EEBFShutdownStateWaitForCompletion,
                            item.mStartResult);
            ret = mergeResult(ret, item.mStartResult);
        }
    }

    /*
     * All accepted waits are now active. Process their completion contexts.
     * Timeout/Busy results are retried immediately; transient access/network
     * errors are retried once more after the initial participant queue.
     */
    vector<IEBFShutdownParticipant*> deferredCompletion;

    for (size_t i = 0; i < waitItems.size(); ++i) {
        IEBFShutdownParticipant* participant = waitItems[i].mParticipant;
        shared_ptr<CEBFShutdownWaitContext> context = waitItems[i].mContext;
        EEBFResult waitResult = normalizeResult(context->Wait());
        unsigned int attempt = 1;

        while ((waitResult == EEBFResTimeout || waitResult == EEBFResBusy) &&
               attempt < SHUTDOWN_RETRY_COUNT) {
            this_thread::sleep_for(milliseconds(SHUTDOWN_RETRY_DELAY_MS));
            context = make_shared<CEBFShutdownWaitContext>();
            EEBFResult startResult =
                participant->WaitForShutdownComplete(context);
            ++attempt;

            if (startResult == EEBFResNotSupported) {
                waitResult = EEBFResOk;
            } else if (startResult == EEBFResOk) {
                waitResult = normalizeResult(context->Wait());
            } else {
                waitResult = normalizeResult(startResult);
            }
        }

        if (isDeferredResult(waitResult)) {
            deferredCompletion.push_back(participant);
        } else {
            savePhaseResult(participant, EEBFShutdownStateWaitForCompletion,
                            waitResult);
            ret = mergeResult(ret, waitResult);
        }

        waitItems[i].mContext.reset();
        context.reset();
    }

    /* Retry pending/access/network/I/O completion results at the queue end. */
    for (size_t i = 0; i < deferredCompletion.size(); ++i) {
        IEBFShutdownParticipant* participant = deferredCompletion[i];
        shared_ptr<CEBFShutdownWaitContext> context =
            make_shared<CEBFShutdownWaitContext>();
        EEBFResult waitResult = EEBFResUnknown;
        unsigned int attempt = 0;

        do {
            EEBFResult startResult =
                participant->WaitForShutdownComplete(context);
            ++attempt;

            if (startResult == EEBFResNotSupported) {
                waitResult = EEBFResOk;
                break;
            } else if (startResult == EEBFResOk) {
                waitResult = normalizeResult(context->Wait());
            } else {
                waitResult = normalizeResult(startResult);
            }

            if (waitResult != EEBFResTimeout && waitResult != EEBFResBusy) {
                break;
            }

            if (attempt < SHUTDOWN_RETRY_COUNT) {
                this_thread::sleep_for(milliseconds(SHUTDOWN_RETRY_DELAY_MS));
                context = make_shared<CEBFShutdownWaitContext>();
            }
        } while (attempt < SHUTDOWN_RETRY_COUNT);

        savePhaseResult(participant, EEBFShutdownStateWaitForCompletion,
                        waitResult);
        ret = mergeResult(ret, waitResult);
        context.reset();
    }

    return ret;
}

void CEBFShutdown::notifyPolicyChange(uint32_t aPolicy) {
    vector<IEBFShutdownParticipant*> participants;

    {
        lock_guard<mutex> lock(mRegistryMtx);
        (void)lock;

        participants = mParticipantOrder;
    }

    for (size_t i = 0; i < participants.size(); ++i) {
        IEBFShutdownParticipant* participant = nullptr;
        {
            lock_guard<mutex> lock(mRegistryMtx);
            (void)lock;
            TParticipantMap::iterator it = mParticipants.find(participants[i]);
            if (it != mParticipants.end()) {
                participant = it->second.mParticipant;
            }
        }

        if (participant) {
            participant->NotifyOnPolicyChange(aPolicy);
        }
    }
}

}  // namespace ebf
