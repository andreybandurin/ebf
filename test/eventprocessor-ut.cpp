/*
 * eventprocessor-ut.cpp - Unit tests for CEBFEventProcessor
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
 */

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <memory>

#include "CEBFEventProcessor.hpp"
#include "IEBFEventProcessor.hpp"
#include "IEBFShutdownParticipant.hpp"
#include "IEBFrameworkInternal.hpp"
#include "TEBFEvent.hpp"

namespace {

using namespace std;
using namespace ebf;

EBF_DECLARE_EVENT(CEventProcessorTestEvent, IEventProcessorTestEventConsumer)
EBF_DECLARE_DATA_EVENT(CEventProcessorTestDataEvent,
                       IEventProcessorTestDataEventConsumer, int)

class EventProcessorTestEventConsumer
    : public IEventProcessorTestEventConsumer {
public:
    EventProcessorTestEventConsumer() : mEventCount(0) {}

    void HandleEvent(const CEventProcessorTestEvent&) override {
        ++mEventCount;
    }

    int EventCount() const { return mEventCount; }

private:
    int mEventCount;
};

class EventProcessorTestDataEventConsumer
    : public IEventProcessorTestDataEventConsumer {
public:
    EventProcessorTestDataEventConsumer() : mEventCount(0), mLastValue(0) {}

    void HandleEvent(const CEventProcessorTestDataEvent& aEvent) override {
        ++mEventCount;
        mLastValue = aEvent.Data();
    }

    int EventCount() const { return mEventCount; }
    int LastValue() const { return mLastValue; }

private:
    int mEventCount;
    int mLastValue;
};

class SelfUnsubscribingEventConsumer : public IEventProcessorTestEventConsumer {
public:
    explicit SelfUnsubscribingEventConsumer(IEBFEventProcessor& aProcessor)
        : mProcessor(aProcessor)
        , mEventCount(0)
        , mUnsubscribeResult(EEBFResUnknown) {}

    void HandleEvent(const CEventProcessorTestEvent&) override {
        ++mEventCount;
        mUnsubscribeResult = mProcessor.UnsubscribeConsumer(this);
    }

    int EventCount() const { return mEventCount; }
    EEBFResult UnsubscribeResult() const { return mUnsubscribeResult; }

private:
    IEBFEventProcessor& mProcessor;
    int mEventCount;
    EEBFResult mUnsubscribeResult;
};

class CEBFEventProcessorTest : public ::testing::Test {
protected:
    void SetUp() override {
        mFramework.reset(IEBFramework::Create(EBF_MAINLOOP_TIMEOUT_INFINITE,
                                              EBF_NO_WATCHDOG,
                                              EEBFLogSeverityMax));
        ASSERT_NE(nullptr, mFramework.get());

        // The processor is tested directly, while the framework supplies the
        // internal services used for callback lifetime accounting.
        IEBFrameworkInternal* frameworkInternal =
            dynamic_cast<IEBFrameworkInternal*>(mFramework.get());
        ASSERT_NE(nullptr, frameworkInternal);

        mProcessor.reset(IEBFEventProcessor::Create(*frameworkInternal));
        ASSERT_NE(nullptr, mProcessor.get());

        mShutdownParticipant =
            dynamic_cast<IEBFShutdownParticipant*>(mProcessor.get());
        ASSERT_NE(nullptr, mShutdownParticipant);
    }

    // Members are destroyed in reverse order: the standalone event processor
    // is destroyed before the framework that provides its internal services.
    unique_ptr<IEBFramework> mFramework;
    unique_ptr<IEBFEventProcessor> mProcessor;
    IEBFShutdownParticipant* mShutdownParticipant = nullptr;
};

TEST_F(CEBFEventProcessorTest, NewProcessorHasNoPendingWork) {
    EXPECT_TRUE(mProcessor->NothingToDo());
    EXPECT_FALSE(mProcessor->IsEventProcessingInProgress());
}

TEST_F(CEBFEventProcessorTest, EventIsDeliveredToEverySubscribedConsumer) {
    EventProcessorTestEventConsumer firstConsumer;
    EventProcessorTestEventConsumer secondConsumer;

    ASSERT_EQ(EEBFResOk, mProcessor->SubscribeConsumer(&firstConsumer));
    ASSERT_EQ(EEBFResOk, mProcessor->SubscribeConsumer(&secondConsumer));

    EXPECT_EQ(EEBFResOk,
              mProcessor->SendEvent(CEventProcessorTestEvent()));
    EXPECT_FALSE(mProcessor->NothingToDo());

    // One Tick() invokes one consumer. A following Tick() advances to the
    // next consumer, and the final Tick() removes the fully delivered event.
    mProcessor->Tick();
    EXPECT_EQ(1, firstConsumer.EventCount());
    EXPECT_EQ(0, secondConsumer.EventCount());
    EXPECT_TRUE(mProcessor->IsEventProcessingInProgress());

    mProcessor->Tick();
    EXPECT_EQ(1, secondConsumer.EventCount());
    EXPECT_TRUE(mProcessor->IsEventProcessingInProgress());

    mProcessor->Tick();
    EXPECT_FALSE(mProcessor->IsEventProcessingInProgress());
    EXPECT_TRUE(mProcessor->NothingToDo());
}

TEST_F(CEBFEventProcessorTest, EventIsDeliveredOnlyToItsTargetConsumer) {
    EventProcessorTestEventConsumer firstConsumer;
    EventProcessorTestEventConsumer secondConsumer;

    ASSERT_EQ(EEBFResOk, mProcessor->SubscribeConsumer(&firstConsumer));
    ASSERT_EQ(EEBFResOk, mProcessor->SubscribeConsumer(&secondConsumer));

    EXPECT_EQ(EEBFResOk,
              mProcessor->SendEvent(CEventProcessorTestEvent(&secondConsumer)));
    mProcessor->Tick();
    EXPECT_EQ(0, firstConsumer.EventCount());

    mProcessor->Tick();
    EXPECT_EQ(1, secondConsumer.EventCount());

    mProcessor->Tick();
    EXPECT_TRUE(mProcessor->NothingToDo());
}

TEST_F(CEBFEventProcessorTest, DataEventPreservesItsPayload) {
    EventProcessorTestDataEventConsumer consumer;
    ASSERT_EQ(EEBFResOk, mProcessor->SubscribeConsumer(&consumer));

    EXPECT_EQ(EEBFResOk,
              mProcessor->SendEvent(CEventProcessorTestDataEvent(42)));
    mProcessor->Tick();
    mProcessor->Tick();

    EXPECT_EQ(1, consumer.EventCount());
    EXPECT_EQ(42, consumer.LastValue());
    EXPECT_TRUE(mProcessor->NothingToDo());
}

TEST_F(CEBFEventProcessorTest, EventWithoutConsumersIsDiscarded) {
    EXPECT_EQ(EEBFResOk,
              mProcessor->SendEvent(CEventProcessorTestEvent()));

    EXPECT_FALSE(mProcessor->NothingToDo());
    mProcessor->Tick();
    EXPECT_TRUE(mProcessor->NothingToDo());
    EXPECT_FALSE(mProcessor->IsEventProcessingInProgress());
}

TEST_F(CEBFEventProcessorTest, SubscriptionValidatesNullAndDuplicateConsumers) {
    EventProcessorTestEventConsumer consumer;

    EXPECT_EQ(EEBFResInvalidArgument, mProcessor->SubscribeConsumer(nullptr));
    EXPECT_EQ(EEBFResOk, mProcessor->SubscribeConsumer(&consumer));
    EXPECT_EQ(EEBFResAlreadyExists, mProcessor->SubscribeConsumer(&consumer));
}

TEST_F(CEBFEventProcessorTest, UnsubscriptionValidatesNullAndUnknownConsumers) {
    EventProcessorTestEventConsumer consumer;

    EXPECT_EQ(EEBFResInvalidArgument, mProcessor->UnsubscribeConsumer(nullptr));
    EXPECT_EQ(EEBFResInvalidArgument,
              mProcessor->UnsubscribeConsumer(&consumer));

    ASSERT_EQ(EEBFResOk, mProcessor->SubscribeConsumer(&consumer));
    EXPECT_EQ(EEBFResOk, mProcessor->UnsubscribeConsumer(&consumer));
    EXPECT_EQ(EEBFResInvalidArgument,
              mProcessor->UnsubscribeConsumer(&consumer));
}

TEST_F(CEBFEventProcessorTest,
       RemovedConsumerCanBeSubscribedAgainBeforeCleanup) {
    EventProcessorTestEventConsumer consumer;

    ASSERT_EQ(EEBFResOk, mProcessor->SubscribeConsumer(&consumer));
    ASSERT_EQ(EEBFResOk, mProcessor->UnsubscribeConsumer(&consumer));
    EXPECT_EQ(EEBFResOk, mProcessor->SubscribeConsumer(&consumer));

    EXPECT_EQ(EEBFResOk,
              mProcessor->SendEvent(CEventProcessorTestEvent()));
    mProcessor->Tick();
    mProcessor->Tick();

    EXPECT_EQ(1, consumer.EventCount());
    EXPECT_TRUE(mProcessor->NothingToDo());
}

TEST_F(CEBFEventProcessorTest, ConsumerCanUnsubscribeItselfDuringCallback) {
    SelfUnsubscribingEventConsumer firstConsumer(*mProcessor);
    EventProcessorTestEventConsumer secondConsumer;

    ASSERT_EQ(EEBFResOk, mProcessor->SubscribeConsumer(&firstConsumer));
    ASSERT_EQ(EEBFResOk, mProcessor->SubscribeConsumer(&secondConsumer));

    EXPECT_EQ(EEBFResOk,
              mProcessor->SendEvent(CEventProcessorTestEvent()));
    mProcessor->Tick();

    EXPECT_EQ(1, firstConsumer.EventCount());
    EXPECT_EQ(EEBFResOk, firstConsumer.UnsubscribeResult());

    // Unsubscription is deferred until the processor returns to the idle
    // state, so advancing the current consumer iterator remains safe.
    mProcessor->Tick();
    EXPECT_EQ(1, secondConsumer.EventCount());
    mProcessor->Tick();
    EXPECT_TRUE(mProcessor->NothingToDo());

    EXPECT_EQ(EEBFResOk,
              mProcessor->SendEvent(CEventProcessorTestEvent()));
    mProcessor->Tick();
    mProcessor->Tick();

    EXPECT_EQ(1, firstConsumer.EventCount());
    EXPECT_EQ(2, secondConsumer.EventCount());
}

TEST_F(CEBFEventProcessorTest, RunThreadLifecycleRejectsDuplicateRegistration) {
    EXPECT_EQ(EEBFResOk, mProcessor->NotifyRunThreadStarted());
    EXPECT_EQ(EEBFResAlreadyExists, mProcessor->NotifyRunThreadStarted());

    shared_ptr<CEBFShutdownWaitContext> context =
        make_shared<CEBFShutdownWaitContext>();
    ASSERT_EQ(EEBFResOk,
              mShutdownParticipant->WaitForShutdownComplete(context));

    // Run() publishes this context when its registered thread exits. The test
    // completes it explicitly after verifying the hand-off.
    EXPECT_EQ(context, mProcessor->NotifyRunThreadExited());
    EXPECT_EQ(EEBFResOk, context->SetResult(EEBFResOk));
    EXPECT_EQ(EEBFResOk, context->Wait());
}

TEST_F(CEBFEventProcessorTest,
       ShutdownCompletesImmediatelyWhenRunThreadIsInactive) {
    shared_ptr<CEBFShutdownWaitContext> context =
        make_shared<CEBFShutdownWaitContext>();

    EXPECT_EQ(EEBFResOk,
              mShutdownParticipant->WaitForShutdownComplete(context));
    EXPECT_EQ(EEBFResOk, context->Wait());
}

TEST_F(CEBFEventProcessorTest, PrepareShutdownClearsQueueAndRejectsNewWork) {
    EventProcessorTestEventConsumer consumer;
    ASSERT_EQ(EEBFResOk, mProcessor->SubscribeConsumer(&consumer));

    EXPECT_EQ(EEBFResOk,
              mProcessor->SendEvent(CEventProcessorTestEvent()));
    EXPECT_FALSE(mProcessor->NothingToDo());

    EXPECT_EQ(EEBFResOk, mShutdownParticipant->PrepareShutdown(EBF_SF_NONE));
    EXPECT_TRUE(mProcessor->NothingToDo());
    EXPECT_EQ(EEBFResInvalidState, mProcessor->SubscribeConsumer(&consumer));

    // Events arriving after shutdown preparation are rejected explicitly.
    EXPECT_EQ(EEBFResInvalidState,
              mProcessor->SendEvent(CEventProcessorTestEvent()));
    EXPECT_TRUE(mProcessor->NothingToDo());
    mProcessor->Tick();
    EXPECT_EQ(0, consumer.EventCount());
}

TEST_F(CEBFEventProcessorTest, RunThreadCannotStartAfterShutdownPreparation) {
    EXPECT_EQ(EEBFResOk, mShutdownParticipant->PrepareShutdown(EBF_SF_NONE));
    EXPECT_EQ(EEBFResInvalidState, mProcessor->NotifyRunThreadStarted());
}

}  // namespace
