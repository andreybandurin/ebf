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
#include "IEBFShutdownParticipant.hpp"

namespace ebf {

class CEBFEventRemovableConsumer;

class CEBFEventProcessor : public IEBFEventProcessor,
                           public IEBFShutdownParticipant {
public:
    CEBFEventProcessor(IEBFrameworkInternal& aParent);
    virtual ~CEBFEventProcessor();

    /* IEBFEventProcessor */
    EEBFResult NotifyRunThreadStarted() override;
    std::shared_ptr<CEBFShutdownWaitContext> NotifyRunThreadExited() override;
    std::shared_ptr<CEBFShutdownWaitContext> ForceRunThreadExited() override;
    void Tick() override;

    /* IEBFShutdownParticipant */
    EEBFResult PrepareShutdown(uint32_t aPolicy) override;
    EEBFResult StartShutdown() override;
    EEBFResult WaitForShutdownComplete(
        std::shared_ptr<CEBFShutdownWaitContext> aContext) override;
    EEBFResult FinalizeShutdown() override;
    void NotifyOnPolicyChange(uint32_t aNewPolicy) override;
    bool IsEventProcessingInProgress() const override;
    bool NothingToDo() const override;

    EEBFResult SubscribeConsumer(IEBFEventConsumer* aConsumer) override;
    EEBFResult UnsubscribeConsumer(IEBFEventConsumer* aConsumer) override;

    EEBFResult SendEvent(const IEBFEvent& aEvent) override;

protected:
    enum EEPState {
        EEPStateNotInitialized = 0,
        EEPStateIdle,
        EEPStateEventProcessing,
        EEPStateMax
    };

    EEBFResult init() override;
    EEBFResult sendEvent(std::shared_ptr<IEBFEvent> aEvent);

    /* Events processing internals  */
    IEBFEventConsumer* resetFirstConsumer();
    IEBFEventConsumer* getNextConsumer();
    std::shared_ptr<IEBFEvent> getProcessingEvent(
        const IEBFEventConsumer* aConsumer);

protected:
    std::atomic<EEPState> mState;
    static const char* strState(EEPState aState);

    std::list<CEBFEventRemovableConsumer> mConsumerList;
    std::list<CEBFEventRemovableConsumer>::const_iterator mConsumerIt;
    mutable std::mutex mConsumerMtx;

    std::queue<std::shared_ptr<IEBFEvent>> mEventQueue;
    mutable std::mutex mEventMtx;

    // Run() owns event processing; shutdown waits for that call to return.
    std::atomic_bool mShutdownPrepared{false};
    std::mutex mShutdownMtx;
    bool mRunThreadActive = false;
    std::atomic_bool mUserCallbackActive{false};
    std::shared_ptr<CEBFShutdownWaitContext> mShutdownWaitContext;
};

}  // namespace ebf

#endif /* CEBFEVENTPROCESSOR_HPP_ */
