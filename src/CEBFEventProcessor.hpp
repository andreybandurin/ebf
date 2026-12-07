/*****************************************************************************
 * CEBFEventProcessor.hpp - EBF Event processing class declaration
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

#ifndef CEBFEVENTPROCESSOR_HPP_
#define CEBFEVENTPROCESSOR_HPP_

#include <atomic>
#include <list>
#include <mutex>
#include <queue>

#include "IEBFEventProcessor.hpp"

class IEBFramework;

using Consumers = std::list<IEBFEventConsumer*>;
using AddedConsumers = std::list<IEBFEventConsumer*>;
using Consumer2Remove = std::pair<std::string, IEBFEventConsumer*>;
using RemovedConsumers = std::list<Consumer2Remove>;

class CEBFEventProcessor : public IEBFEventProcessor {
public:
    CEBFEventProcessor(IEBFramework& aParent);
    virtual ~CEBFEventProcessor();

    EEBFResult Init() override;
    void Tick() override;
    bool NothingToDo() const override;

    EEBFResult SubscribeConsumer(IEBFEventConsumer* aConsumer) override;
    EEBFResult UnsubscribeConsumer(IEBFEventConsumer* aConsumer) override;

    void SendEvent(const IEBFEvent& aEvent) override;

protected:
    void sendEvent(std::shared_ptr<IEBFEvent> aEvent);

protected:
    enum EEPState {
        EEPStateNotInitialized = 0,
        EEPStateIdle,
        EEPStateEventProcessing,
        EEPStateConsumerMgmt,
        EEPStateMax
    };

    void addRemoveConsumers();

protected:
    IEBFramework& mEBF;
    std::atomic<EEPState> mState;
    static const char* StrEEPState[];

    Consumers mConsumerList;
    AddedConsumers mAddConsumerList;
    RemovedConsumers mRemoveConsumerList;
    Consumers::const_iterator mConsumerIt;
    mutable std::mutex mConsumerMtx;
    mutable std::mutex mConsumerMgmtMtx;

    std::queue<std::shared_ptr<IEBFEvent>> mEventQueue;
    mutable std::mutex mEventMtx;
};

#endif /* CEBFEVENTPROCESSOR_HPP_ */
