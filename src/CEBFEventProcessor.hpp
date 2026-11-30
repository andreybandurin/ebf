/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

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

    EEBFResult init() override;
    void Tick() override;
    bool NothingToDo() const override;

    EEBFResult SubscribeConsumer(IEBFEventConsumer* aConsumer) override;
    EEBFResult UnsubscribeConsumer(IEBFEventConsumer* aConsumer) override;

    void SendEvent(const IEBFEvent& aEvent) override;

protected:
    void SendEvent(std::shared_ptr<IEBFEvent> aEvent);

protected:
    enum EEPState {
        EEPStateIdle = 0,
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
