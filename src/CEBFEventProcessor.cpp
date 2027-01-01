/*****************************************************************************
 * CEBFEventProcessor.cpp - EBF Event processing implementation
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

#include <algorithm>

#if defined(__GNUC__) && defined(__unix__)
#include <cxxabi.h>
#endif
#include <iostream>

#include "CEBFEventProcessor.hpp"
#include "CEBFLogger.hpp"
#include "IEBFEvent.hpp"
#include "IEBFTimerEvent.hpp"
#include "IEBFrameworkInternal.hpp"

namespace ebf {

using namespace std;

class CEBFEventRemovableConsumer {
public:
    explicit CEBFEventRemovableConsumer(IEBFEventConsumer* aConsumer)
        : mConsumer(aConsumer), mRemoved(false) {}
    virtual ~CEBFEventRemovableConsumer() = default;

    CEBFEventRemovableConsumer(const CEBFEventRemovableConsumer&) = default;
    CEBFEventRemovableConsumer(CEBFEventRemovableConsumer&&) = default;
    CEBFEventRemovableConsumer& operator=(const CEBFEventRemovableConsumer&) =
        default;
    CEBFEventRemovableConsumer& operator=(CEBFEventRemovableConsumer&&) =
        default;

    operator IEBFEventConsumer*() const { return mConsumer; }
    operator IEBFEventConsumer*() { return mConsumer; }

    void Remove() { mRemoved = true; }
    void Restore() { mRemoved = false; }
    bool IsRemoved() const { return mRemoved; }

private:
    IEBFEventConsumer* mConsumer = nullptr;
    std::atomic_bool mRemoved;
};

const char* CEBFEventProcessor::strState(EEPState aState) {
    static const char* const names[] = {
        "EEPStateNotInitialized", "EEPStateIdle", "EEPStateEventProcessing",
        "EEPStateMax"};
    static_assert(sizeof(names) / sizeof(names[0]) == EEPStateMax + 1,
                  "EEPState name table size mismatch");
    const int index = static_cast<int>(aState);
    return (index >= 0 && index <= EEPStateMax) ? names[index]
                                                : names[EEPStateMax];
}

IEBFEventProcessor* IEBFEventProcessor::Create(IEBFrameworkInternal& aEBF) {
    IEBFEventProcessor* ret = nullptr;

    try {
        ret = new CEBFEventProcessor(aEBF);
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

CEBFEventProcessor::CEBFEventProcessor(IEBFrameworkInternal& aParent)
    : IEBFEventProcessor(aParent)
    , mState(EEPStateNotInitialized)
    , mConsumerIt(mConsumerList.cend()) {
    EBF_TRACE_FUNC();
}

CEBFEventProcessor::~CEBFEventProcessor() {
    EBF_TRACE_FUNC();
}

EEBFResult CEBFEventProcessor::NotifyRunThreadStarted() {
    EEBFResult ret = EEBFResOk;
    lock_guard<mutex> lock(mShutdownMtx);
    (void)lock;

    if (mShutdownPrepared) {
        ret = EEBFResInvalidState;
    } else if (mRunThreadActive) {
        ret = EEBFResAlreadyExists;
    } else {
        mRunThreadActive = true;
    }

    return ret;
}

shared_ptr<CEBFShutdownWaitContext>
CEBFEventProcessor::NotifyRunThreadExited() {
    shared_ptr<CEBFShutdownWaitContext> ret;

    {
        lock_guard<mutex> lock(mShutdownMtx);
        (void)lock;

        mRunThreadActive = false;
        ret = mShutdownWaitContext;
    }

    return ret;
}

std::shared_ptr<CEBFShutdownWaitContext>
CEBFEventProcessor::ForceRunThreadExited() {
    /*
     * Reset run and callback state whenever the Run() thread leaves. On
     * Windows the watchdog invokes this explicitly because TerminateThread
     * bypasses the thread's C++ stack guards.
     */
    if (mUserCallbackActive.exchange(false)) {
        mEBF.LeaveUserCallback();
    }
    mState = EEPStateIdle;
    return NotifyRunThreadExited();
}

EEBFResult CEBFEventProcessor::PrepareShutdown(uint32_t) {
    {
        lock_guard<mutex> lock(mShutdownMtx);
        (void)lock;

        // Prevent new Run() calls and callback admission before draining the
        // loop.
        mShutdownPrepared = true;
    }

    {
        lock_guard<mutex> lock(mEventMtx);
        (void)lock;

        // Synchronize the state reset with Tick()'s event-queue access. This
        // also prevents an empty-queue assertion if Tick() was already active.
        mState = EEPStateIdle;

        // Events not delivered before shutdown are no longer processable.
        while (!mEventQueue.empty()) {
            mEventQueue.pop();
        }
    }

    return EEBFResOk;
}

EEBFResult CEBFEventProcessor::StartShutdown() {
    // Wake a Run() call that may be sleeping and make it leave its loop.
    EEBFResult ret = mEBF.Abort();
    if (ret == EEBFResInvalidState) {
        // Exit()/Abort() may already have closed the framework.
        ret = EEBFResOk;
    }

    return ret;
}

EEBFResult CEBFEventProcessor::WaitForShutdownComplete(
    shared_ptr<CEBFShutdownWaitContext> aContext) {
    EEBFResult ret = EEBFResOk;
    bool runThreadActive = false;

    if (!aContext) {
        ret = EEBFResInvalidArgument;
    } else {
        {
            lock_guard<mutex> lock(mShutdownMtx);
            (void)lock;

            if (mShutdownWaitContext) {
                ret = EEBFResAlreadyExists;
            } else {
                mShutdownWaitContext = aContext;
                runThreadActive = mRunThreadActive;
            }
        }

        if (ret == EEBFResOk && !runThreadActive) {
            (void)aContext->SetResult(EEBFResOk);
        }
    }

    return ret;
}

EEBFResult CEBFEventProcessor::FinalizeShutdown() {
    lock_guard<mutex> lock(mShutdownMtx);
    (void)lock;

    mShutdownWaitContext.reset();

    return EEBFResOk;
}

void CEBFEventProcessor::NotifyOnPolicyChange(uint32_t) {
    // Event processing has no policy-dependent shutdown actions.
}

void CEBFEventProcessor::Tick() {
    EEPState old_state(mState);
    bool canProcess = !mShutdownPrepared;

    if (canProcess) {
        do {
            IEBFEventConsumer* consumer = nullptr;
            shared_ptr<IEBFEvent> event;

            /* Get consumer */
            {
                lock_guard<mutex> lockCon(mConsumerMtx);
                (void)lockCon;

                if (EEPStateIdle == mState) {
                    /* Cleanup consumers list */
                    mConsumerList.remove_if(
                        [](CEBFEventRemovableConsumer& consumer) {
                            return consumer.IsRemoved();
                        });
                    consumer = resetFirstConsumer();
                } else if (EEPStateEventProcessing == mState) {
                    consumer = getNextConsumer();
                } else {
                    break;
                }
            }

            /* Get the event to process or destroy already processed
             * one if no more consumers */
            event = getProcessingEvent(consumer);

            if (consumer && event &&
                (!event->Consumer() || event->Consumer() == consumer)) {
                bool callbackAdmitted = false;

                /*
                 * Serialize callback admission with PrepareShutdown().
                 * Once preparation has completed, no new user callback can
                 * begin, even if Tick() had already selected its event.
                 */
                {
                    lock_guard<mutex> lock(mShutdownMtx);
                    (void)lock;

                    if (!mShutdownPrepared) {
                        mEBF.EnterUserCallback();
                        mUserCallbackActive = true;
                        callbackAdmitted = true;
                    }
                }

                if (callbackAdmitted) {
                    EBF_LOG_TRACE("Processing of event %s by consumer %s",
                                  event->LogType().c_str(),
                                  consumer->LogType().c_str());

#ifdef EBF_CALL_WATCHDOG_DIRECTLY
                    const CEBFPlatformDependent::ThreadCancellationState
                        cancellationState =
                            CEBFPlatformDependent::EnableAsynchronousCancellation();
                    (void)mEBF.WatchRunThread();
#endif
                    try {
                        consumer->HandleEvent(*event);
#if defined(__GNUC__) && defined(__unix__)
                    } catch (__cxxabiv1::__forced_unwind&) {
                        /*
                         * The watchdog has already detached this Run thread
                         * from its timer. Let the Run-thread exit guard release
                         * callback state without re-entering the watchdog lock.
                         */
                        throw;
#endif
                    } catch (...) {
#ifdef EBF_CALL_WATCHDOG_DIRECTLY
                        CEBFPlatformDependent::SetDeferredCancellation();
                        (void)mEBF.CoolDownRunThread();
#endif
                        if (mUserCallbackActive.exchange(false)) {
                            mEBF.LeaveUserCallback();
                        }
#ifdef EBF_CALL_WATCHDOG_DIRECTLY
                        CEBFPlatformDependent::RestoreCancellationState(
                            cancellationState);
#endif
                        throw;
                    }
#ifdef EBF_CALL_WATCHDOG_DIRECTLY
                    CEBFPlatformDependent::SetDeferredCancellation();
                    (void)mEBF.CoolDownRunThread();
#endif
                    if (mUserCallbackActive.exchange(false)) {
                        mEBF.LeaveUserCallback();
                    }
#ifdef EBF_CALL_WATCHDOG_DIRECTLY
                    CEBFPlatformDependent::RestoreCancellationState(
                        cancellationState);
#endif
                }
            }

        } while (0);
    }

    if (old_state != mState) {
        EBF_LOG_DEBUG("State %s => %s", strState(old_state), strState(mState));
    }
}

bool CEBFEventProcessor::IsEventProcessingInProgress() const {
    return mState == EEPStateEventProcessing;
}

bool CEBFEventProcessor::NothingToDo() const {
    lock_guard<mutex> lockEvt(mEventMtx);
    (void)lockEvt;

    return (EEPStateIdle == mState && (0 == mEventQueue.size()));
}

EEBFResult CEBFEventProcessor::SubscribeConsumer(IEBFEventConsumer* aConsumer) {
    EEBFResult ret = EEBFResOk;

    if (!aConsumer) {
        EBF_LOG_ERROR_NA("Unable to subscribe an ampty consumer!");
        ret = EEBFResInvalidArgument;
    } else {
        lock_guard<mutex> shutdownLock(mShutdownMtx);
        (void)shutdownLock;

        if (mShutdownPrepared) {
            ret = EEBFResInvalidState;
        } else {
            lock_guard<mutex> lock(mConsumerMtx);
            auto it = find_if(mConsumerList.begin(), mConsumerList.end(),
                              [&](CEBFEventRemovableConsumer& consumerKeeper) {
                                  return consumerKeeper == aConsumer;
                              });
            (void)lock;

            if (it == mConsumerList.end()) {
                mConsumerList.emplace_back(std::move(aConsumer));
                EBF_LOG_INFO("Consumer %s subscribed",
                             aConsumer->LogType().c_str());
            } else if (it->IsRemoved()) {
                EBF_LOG_INFO(
                    "Consumer %s had been previously removed, restore it",
                    aConsumer->LogType().c_str());
                it->Restore();
            } else {
                EBF_LOG_ERROR("Consumer %s already subscribed",
                              aConsumer->LogType().c_str());
                ret = EEBFResAlreadyExists;
            }
        }
    }

    return ret;
}

EEBFResult CEBFEventProcessor::UnsubscribeConsumer(
    IEBFEventConsumer* aConsumer) {
    EEBFResult ret = EEBFResOk;

    if (!aConsumer) {
        EBF_LOG_ERROR_NA("Unable to subscribe an ampty consumer!");
        ret = EEBFResInvalidArgument;
    } else {
        lock_guard<mutex> lock(mConsumerMtx);
        auto it = find_if(mConsumerList.begin(), mConsumerList.end(),
                          [&](CEBFEventRemovableConsumer& consumerKeeper) {
                              return consumerKeeper == aConsumer;
                          });
        (void)lock;

        if (it == mConsumerList.cend()) {
            EBF_LOG_ERROR("Consumer %s not found",
                          aConsumer->LogType().c_str());
            ret = EEBFResInvalidArgument;
        } else if (it->IsRemoved()) {
            EBF_LOG_ERROR("Consumer %s already unsubscribed",
                          aConsumer->LogType().c_str());
            ret = EEBFResInvalidArgument;
        } else {
            it->Remove();
            EBF_LOG_INFO("Consumer %s unsubscribed",
                         aConsumer->LogType().c_str());
        }
    }

    return ret;
}

EEBFResult CEBFEventProcessor::SendEvent(const IEBFEvent& aEvent) {
    return sendEvent(aEvent.Clone());
}

EEBFResult CEBFEventProcessor::init() {
    EEBFResult ret = EEBFResOk;

    if (EEPStateNotInitialized == mState) {
        /* Complete consumers subscribing (if any) */
        mState = EEPStateIdle;
        EBF_LOG_DEBUG_NA("Initied");
    } else {
        ret = EEBFResInvalidState;
        EBF_LOG_ERROR("Wrong state: %s!", strState(mState));
    }

    return ret;
}

EEBFResult CEBFEventProcessor::sendEvent(shared_ptr<IEBFEvent> aEvent) {
    EEBFResult ret = EEBFResOk;
    lock_guard<mutex> lock(mEventMtx);
    (void)lock;

    if (mShutdownPrepared) {
        EBF_LOG_TRACE_NA("Discard event: shutdown is in progress");
        ret = EEBFResInvalidState;
    } else if (!aEvent) {
        ret = EEBFResNoMemory;
    } else {
        EBF_LOG_DEBUG("Event %s received, enqueue. Total events: %u",
                      aEvent->LogType().c_str(), mEventQueue.size() + 1);
        mEventQueue.push(aEvent);
    }

    return ret;
}

IEBFEventConsumer* CEBFEventProcessor::resetFirstConsumer() {
    IEBFEventConsumer* ret = nullptr;

    for (mConsumerIt = mConsumerList.cbegin();
         mConsumerIt != mConsumerList.cend(); ++mConsumerIt) {
        /* Check the first consumer isn't removed */
        if (!mConsumerIt->IsRemoved()) {
            ret = *mConsumerIt;
            break;
        }
    }

    if (!ret) {
        EBF_LOG_TRACE_NA("None consumers subscribed");
    } else {
        ret = static_cast<IEBFEventConsumer*>(*mConsumerIt);
        EBF_LOG_DEBUG("First consumer: %s", ret->LogType().c_str());
    }

    return ret;
}

IEBFEventConsumer* CEBFEventProcessor::getNextConsumer() {
    IEBFEventConsumer* ret = nullptr;

    for (++mConsumerIt; mConsumerIt != mConsumerList.cend(); ++mConsumerIt) {
        /* Check the next consumer isn't removed */
        if (!mConsumerIt->IsRemoved()) {
            ret = *mConsumerIt;
            break;
        }
    }

    if (!ret) {
        EBF_LOG_TRACE_NA("No more consumers to process");
    } else {
        EBF_LOG_DEBUG("Next consumer: %s", ret->LogType().c_str());
    }

    return ret;
}

shared_ptr<IEBFEvent> CEBFEventProcessor::getProcessingEvent(
    const IEBFEventConsumer* aConsumer) {
    shared_ptr<IEBFEvent> ret = nullptr;
    lock_guard<mutex> lockMtx(mEventMtx);
    (void)lockMtx;

    if (mEventQueue.empty()) {
        assert(mState != EEPStateEventProcessing);
        EBF_LOG_TRACE_NA("No more events to process");
    } else if (!aConsumer) {
        EBF_LOG_DEBUG("Event %s processed, dequeue. Total events: %u",
                      mEventQueue.front()->LogType().c_str(),
                      mEventQueue.size() - 1);
        mEventQueue.pop();
        mState = EEPStateIdle;
    } else {
        /* There is a consumer to process the event */
        /* Access to the head of the event queue is safe within the single main
         * thread */
        ret = mEventQueue.front();
        mState = EEPStateEventProcessing;
        EBF_LOG_DEBUG("Event to process: %s", ret->LogType().c_str());
    }

    return ret;
}

}  // namespace ebf
