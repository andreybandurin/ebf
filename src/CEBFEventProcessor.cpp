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
#include <iostream>

#include "CEBFEventProcessor.hpp"
#include "CEBFLogger.hpp"
#include "IEBFEvent.hpp"
#include "IEBFramework.hpp"

using namespace std;

auto isEqual = [](const IEBFEventConsumer* consumer1, const string& type1,
                  const IEBFEventConsumer* consumer2, const string& type2) {
    return consumer1 && consumer2 && consumer1 == consumer2 && type1 == type2;
};

const char* CEBFEventProcessor::StrEEPState[] = {
    "EEPStateNotInitialized", "EEPStateIdle", "EEPStateEventProcessing",
    "EEPStateConsumerMgmt", "EEPStateMax"};

CEBFEventProcessor::CEBFEventProcessor(IEBFramework& aParent)
    : mEBF(aParent), mState(EEPStateIdle), mConsumerIt(mConsumerList.cend()) {
    static_assert(
        sizeof(StrEEPState) / sizeof(StrEEPState[0]) == EEPStateMax + 1,
        "StrEEPState & EEPState size mismatch");
    EBF_TRACE_FUNC();
}

CEBFEventProcessor::~CEBFEventProcessor() {}

EEBFResult CEBFEventProcessor::Init() {
    EEBFResult ret = EEBFResOk;

    if (EEPStateNotInitialized == mState) {
        mState = EEPStateIdle;
        EBF_LOG_INFO_NA("Event processor inited");
    } else {
        ret = EEBFResInvalidState;
        EBF_LOG_ERROR("Wrong state: %s!", StrEEPState[(int)mState]);
    }

    return ret;
}

void CEBFEventProcessor::Tick() {
    EEPState old_state(mState);

    switch (mState.load()) {

        case EEPStateIdle: {
            mEventMtx.lock();
            auto areEvents2Process = mEventQueue.size() > 0;
            mEventMtx.unlock();

            if (areEvents2Process) {
                lock_guard<mutex> lock(mConsumerMtx);
                (void)lock;

                mState = EEPStateEventProcessing;
                mConsumerIt = mConsumerList.cbegin();
            }
        } break;

        case EEPStateEventProcessing: {
            IEBFEventConsumer* consumer = nullptr;
            shared_ptr<IEBFEvent> event;
            bool consumerRemoved = false;
            bool allConsumersProcessed = false;

            /* Has the event been processed by all the consumers? */
            {
                lock_guard<mutex> lockCon(mConsumerMtx);
                (void)lockCon;

                if (mConsumerIt == mConsumerList.cend()) {
                    allConsumersProcessed = true;
                } else {
                    /* Process the event by the next consumer */
                    consumer = *mConsumerIt;
                    ++mConsumerIt;
                }
            }

            if (consumer) {
                lock_guard<mutex> lockMgmt(mConsumerMgmtMtx);
                (void)lockMgmt;

                /* Check whether the consumer has not been removed */
                consumerRemoved =
                    find_if(mRemoveConsumerList.cbegin(),
                            mRemoveConsumerList.cend(),
                            [consumer](const Consumer2Remove& item) {
                                return isEqual(consumer, consumer->Type(),
                                               item.second, item.first);
                            }) == mRemoveConsumerList.cend();
            }

            /* Set/remove an event */
            if (allConsumersProcessed) {
                lock_guard<mutex> lockMtx(mEventMtx);
                (void)lockMtx;

                EBF_LOG_DEBUG(
                    "Event %s processed, dequeue. Remaining events to "
                    "process: "
                    "%u",
                    mEventQueue.front()->Type().c_str(),
                    mEventQueue.size() - 1);
                mEventQueue.pop();
                mState = EEPStateConsumerMgmt;
            } else {
                /* There is a consumer to process the event */
                /* Access to the head of the event queue is safe within the single main thread */
                event = mEventQueue.front();
            }

            if (consumer && !consumerRemoved && event) {
                consumer->HandleEvent(*event);
            }
        } break;

        case EEPStateConsumerMgmt:
            addRemoveConsumers();
            mState = EEPStateIdle;
            break;

        default:
            assert(0);
            break;
    }

    if (old_state != mState) {
        EBF_LOG_INFO("State %s => %s", StrEEPState[(int)old_state],
                     StrEEPState[(int)mState]);
    }
}

bool CEBFEventProcessor::NothingToDo() const {
    lock_guard<mutex> lock(mEventMtx);

    return (EEPStateIdle == mState && (0 == mEventQueue.size()));
}

EEBFResult CEBFEventProcessor::SubscribeConsumer(IEBFEventConsumer* aConsumer) {
    EEBFResult ret = EEBFResOk;

    if (aConsumer) {
        lock_guard<mutex> lockMgmt(mConsumerMgmtMtx);
        (void)lockMgmt;

        for (auto consumer : mAddConsumerList) {
            if (isEqual(consumer, consumer->Type(), aConsumer,
                        aConsumer->Type())) {
                EBF_LOG_ERROR("Consumer %s already subscribed",
                              aConsumer->Type().c_str());
                ret = EEBFResAlreadyExists;
                break;
            }
        }

        if (EEBFResOk == ret) {
            lock_guard<mutex> lockCon(mConsumerMtx);
            (void)lockCon;

            for (auto consumer : mConsumerList) {
                if (isEqual(consumer, consumer->Type(), aConsumer,
                            aConsumer->Type())) {
                    EBF_LOG_ERROR("Consumer %s already subscribed",
                                  aConsumer->Type().c_str());
                    ret = EEBFResAlreadyExists;
                    break;
                }
            }
        }

        if (EEBFResOk == ret) {
            mAddConsumerList.push_back(aConsumer);
            EBF_LOG_INFO("Consumer %s subscribed", aConsumer->Type().c_str());
        }
    } else {
        EBF_LOG_ERROR_NA("Unable to subscribe an ampty consumer!");
        ret = EEBFResInvalidArgument;
    }

    return ret;
}

EEBFResult CEBFEventProcessor::UnsubscribeConsumer(
    IEBFEventConsumer* aConsumer) {
    EEBFResult ret = EEBFResOk;
    lock_guard<mutex> lock(mConsumerMgmtMtx);
    (void)lock;

    for (const auto& consumer : mRemoveConsumerList) {
        if (isEqual(consumer.second, consumer.first, aConsumer,
                    aConsumer->Type())) {
            EBF_LOG_ERROR("Consumer %s already unsubscribed",
                          aConsumer->Type().c_str());
            ret = EEBFResNoEntity;
            break;
        }
    }

    if (EEBFResOk == ret) {
        mRemoveConsumerList.emplace_back(aConsumer->Type(), aConsumer);
        EBF_LOG_INFO("Consumer %s unsubscribed", aConsumer->Type().c_str());
    }

    return ret;
}

void CEBFEventProcessor::SendEvent(const IEBFEvent& aEvent) {
    sendEvent(aEvent.Clone());
}

void CEBFEventProcessor::sendEvent(shared_ptr<IEBFEvent> aEvent) {
    lock_guard<mutex> lock(mEventMtx);
    (void)lock;

    EBF_LOG_DEBUG("Event %s received, enqueue. Total events to process: %u",
                  aEvent->Type().c_str(), mEventQueue.size() + 1);
    mEventQueue.push(aEvent);
}

void CEBFEventProcessor::addRemoveConsumers() {
    lock_guard<mutex> lockMgmt(mConsumerMgmtMtx);
    lock_guard<mutex> lockCons(mConsumerMtx);
    (void)lockMgmt;
    (void)lockCons;

    for (auto consumer : mAddConsumerList) {
        mConsumerList.push_back(consumer);
    }
    mAddConsumerList.clear();

    for (const auto& consumer : mRemoveConsumerList) {
        mConsumerList.remove_if([consumer](IEBFEventConsumer* c) {
            return consumer.second == c && consumer.first == c->Type();
        });
    }
    mRemoveConsumerList.clear();
}
