/*
 * framework-ut.cpp - Unit tests for CEBFramework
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

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <memory>
#include <mutex>
#include <thread>

#include "IEBFAsyncTask.hpp"
#include "IEBFramework.hpp"
#include "TEBFAsyncTaskEvent.hpp"
#include "TEBFEvent.hpp"
#include "TEBFTimerEvent.hpp"

namespace {

using namespace std;
using namespace ebf;

EBF_DECLARE_EVENT(CFrameworkTestEvent, IFrameworkTestEventConsumer)

struct FrameworkTestOrderData {
    uint32_t mOrderId;
    string mStatus;
};

EBF_DECLARE_DATA_EVENT(CFrameworkTestOrderUpdatedEvent,
                       IFrameworkTestOrderUpdatedConsumer,
                       FrameworkTestOrderData)

class FrameworkTestOrderUpdatedConsumer
    : public IFrameworkTestOrderUpdatedConsumer {
public:
    FrameworkTestOrderUpdatedConsumer() : mEventCount(0), mOrderId(0) {}

    void HandleEvent(const CFrameworkTestOrderUpdatedEvent& aEvent) override {
        mOrderId = aEvent.Data().mOrderId;
        mStatus = aEvent.Data().mStatus;
        ++mEventCount;
    }

    int EventCount() const { return mEventCount; }
    uint32_t OrderId() const { return mOrderId; }
    const string& Status() const { return mStatus; }

private:
    int mEventCount;
    uint32_t mOrderId;
    string mStatus;
};

class FrameworkTestEventConsumer : public IFrameworkTestEventConsumer {
public:
    FrameworkTestEventConsumer() : mEventCount(0) {}

    void HandleEvent(const CFrameworkTestEvent&) override { ++mEventCount; }

    int EventCount() const { return mEventCount.load(); }

private:
    atomic<int> mEventCount;
};

struct FrameworkPauseTestState {
    mutex mMtx;
    condition_variable mCnd;
    bool mFirstCallbackSeen = false;
    EEBFResult mPauseResult = EEBFResUnknown;
    int mSecondCallbackCount = 0;
};

class FrameworkPauseTestConsumer : public IFrameworkTestEventConsumer {
public:
    FrameworkPauseTestConsumer(IEBFramework& aFramework,
                               FrameworkPauseTestState& aState,
                               bool aPauseOnEvent)
        : mFramework(aFramework)
        , mState(aState)
        , mPauseOnEvent(aPauseOnEvent) {}

    void HandleEvent(const CFrameworkTestEvent&) override {
        EEBFResult pauseResult = EEBFResOk;
        if (mPauseOnEvent) {
            // Pause from the first consumer's callback. The Run loop must
            // observe the paused state before dispatching to the next consumer.
            pauseResult = mFramework.Pause();
        }

        {
            lock_guard<mutex> lock(mState.mMtx);
            if (mPauseOnEvent) {
                mState.mPauseResult = pauseResult;
                mState.mFirstCallbackSeen = true;
            } else {
                ++mState.mSecondCallbackCount;
            }
        }
        mState.mCnd.notify_all();
    }

private:
    IEBFramework& mFramework;
    FrameworkPauseTestState& mState;
    bool mPauseOnEvent;
};

class FrameworkTestTimerExpiredConsumer : public IEBFTimerExpiredEventConsumer {
public:
    FrameworkTestTimerExpiredConsumer()
        : IEBFTimerExpiredEventConsumer("framework-ut-timer"), mEventCount(0) {}

    void HandleEvent(const CEBFTimerExpiredEvent&) override { ++mEventCount; }

    int EventCount() const { return mEventCount; }

private:
    int mEventCount;
};

struct FrameworkTestAsyncTaskResultData {
    string mMessage;
    uint32_t mProcessedItems;
};

EBF_DECLARE_ASYNC_TASK_DATA_EVENT(CFrameworkTestAsyncTaskCompletedEvent,
                                  IFrameworkTestAsyncTaskCompletedConsumer,
                                  FrameworkTestAsyncTaskResultData)

class FrameworkTestAsyncTaskCompletedConsumer
    : public IFrameworkTestAsyncTaskCompletedConsumer {
public:
    FrameworkTestAsyncTaskCompletedConsumer()
        : IFrameworkTestAsyncTaskCompletedConsumer(
              "framework-ut-async-task-data")
        , mEventCount(0)
        , mResult(EEBFResUnknown)
        , mProcessedItems(0) {}

    void HandleEvent(
        const CFrameworkTestAsyncTaskCompletedEvent& aEvent) override {
        ++mEventCount;
        mResult = aEvent.Result();
        mMessage = aEvent.Data().mMessage;
        mProcessedItems = aEvent.Data().mProcessedItems;
    }

    int EventCount() const { return mEventCount; }
    EEBFResult Result() const { return mResult; }
    const string& Message() const { return mMessage; }
    uint32_t ProcessedItems() const { return mProcessedItems; }

private:
    int mEventCount;
    EEBFResult mResult;
    string mMessage;
    uint32_t mProcessedItems;
};

class FrameworkTestAsyncTaskWithData : public IEBFAsyncTask {
public:
    FrameworkTestAsyncTaskWithData()
        : IEBFAsyncTask("framework-ut-async-task-data", EEBFTaskPriNormal,
                        EBF_NO_WATCHDOG)
        , mExecuted(make_shared<atomic_bool>(false)) {}

    EEBFResult Exec(IEBFramework&) override {
        mExecuted->store(true);
        return EEBFResOk;
    }

    shared_ptr<IEBFAsyncTask> Clone() const override {
        return make_shared<FrameworkTestAsyncTaskWithData>(*this);
    }

    shared_ptr<IEBFAsyncTaskEvent> GetResult(
        EEBFResult aResult) const override {
        FrameworkTestAsyncTaskResultData data = {"task result payload", 23u};
        return make_shared<CFrameworkTestAsyncTaskCompletedEvent>(
            Name(), aResult, data);
    }

    bool Executed() const { return mExecuted->load(); }

private:
    shared_ptr<atomic_bool> mExecuted;
};

class FrameworkTestAsyncTask : public IEBFAsyncTask {
public:
    FrameworkTestAsyncTask()
        : IEBFAsyncTask("framework-ut-async-task", EEBFTaskPriNormal,
                        EBF_NO_WATCHDOG)
        , mExecuted(make_shared<atomic_bool>(false)) {}

    EEBFResult Exec(IEBFramework&) override {
        mExecuted->store(true);
        return EEBFResOk;
    }

    shared_ptr<IEBFAsyncTask> Clone() const override {
        return make_shared<FrameworkTestAsyncTask>(*this);
    }

    bool Executed() const { return mExecuted->load(); }

private:
    shared_ptr<atomic_bool> mExecuted;
};

struct FrameworkWatchdogTaskState {
    atomic_bool mStarted{false};
    atomic_bool mRelease{false};
};

class FrameworkWatchdogAsyncTask : public IEBFAsyncTask {
public:
    explicit FrameworkWatchdogAsyncTask(
        const shared_ptr<FrameworkWatchdogTaskState>& aState)
        : IEBFAsyncTask("framework-watchdog-async-task", EEBFTaskPriNormal,
                        500)
        , mState(aState) {}

    EEBFResult Exec(IEBFramework&) override {
        mState->mStarted = true;
        while (!mState->mRelease.load()) {
            this_thread::sleep_for(chrono::milliseconds(1));
        }
        return EEBFResOk;
    }

    shared_ptr<IEBFAsyncTask> Clone() const override {
        return make_shared<FrameworkWatchdogAsyncTask>(*this);
    }

private:
    shared_ptr<FrameworkWatchdogTaskState> mState;
};

class FrameworkWatchdogAsyncTaskCompletedConsumer
    : public IEBFAsyncTaskCompletedEventConsumer {
public:
    FrameworkWatchdogAsyncTaskCompletedConsumer()
        : IEBFAsyncTaskCompletedEventConsumer("framework-watchdog-async-task")
        , mCompleted(false)
        , mResult(EEBFResUnknown) {}

    void HandleEvent(const CEBFAsyncTaskCompletedEvent& aEvent) override {
        mResult = aEvent.Result();
        mCompleted = true;
    }

    bool Completed() const { return mCompleted.load(); }
    EEBFResult Result() const { return mResult.load(); }

private:
    atomic_bool mCompleted;
    atomic<EEBFResult> mResult;
};

struct FrameworkWatchdogRunState {
    atomic<int> mCallbackCount{0};
    atomic_bool mFirstCallbackEntered{false};
    atomic_bool mReleaseFirstCallback{false};
    atomic_bool mSecondCallbackProcessed{false};
};

class FrameworkWatchdogRunConsumer : public IFrameworkTestEventConsumer {
public:
    explicit FrameworkWatchdogRunConsumer(
        const shared_ptr<FrameworkWatchdogRunState>& aState)
        : mState(aState) {}

    void HandleEvent(const CFrameworkTestEvent&) override {
        const int callback = ++mState->mCallbackCount;
        if (callback == 1) {
            mState->mFirstCallbackEntered = true;
            while (!mState->mReleaseFirstCallback.load()) {
                this_thread::sleep_for(chrono::milliseconds(1));
            }
        } else if (callback >= 3) {
            /*
             * The event whose first callback was terminated remains queued.
             * Run(0) replays it after recovery; the third callback is the
             * separate application event sent to the restarted Run() thread.
             */
            mState->mSecondCallbackProcessed = true;
        }
    }

private:
    shared_ptr<FrameworkWatchdogRunState> mState;
};

class CEBFrameworkTest : public ::testing::Test {
protected:
    void SetUp() override {
        mFramework.reset(IEBFramework::Create(EBF_MAINLOOP_TIMEOUT_INFINITE,
                                              EBF_NO_WATCHDOG,
                                              EEBFLogSeverityMax));
        ASSERT_NE(nullptr, mFramework.get());
    }

    unique_ptr<IEBFramework> mFramework;
};

TEST_F(CEBFrameworkTest, CreateInitializesFramework) {
    EXPECT_TRUE(mFramework->NothingToDo());
    EXPECT_EQ(EEBFResOk, mFramework->Pause());
    EXPECT_EQ(EEBFResOk, mFramework->Resume());
}

TEST(CEBFrameworkLifecycleTest, RepeatedCreateShutdownAndDestroy) {
    // Each framework instance starts its own timer worker. Repeating the full
    // lifecycle stresses the worker's transition from condition-variable wait
    // to shutdown, including the notification-before-wait race.
    for (int i = 0; i < 500; ++i) {
        unique_ptr<IEBFramework> framework(
            IEBFramework::Create(EBF_MAINLOOP_TIMEOUT_INFINITE, EBF_NO_WATCHDOG,
                                 EEBFLogSeverityMax));
        ASSERT_NE(nullptr, framework.get()) << "Iteration: " << i;
        EXPECT_EQ(EEBFResOk, framework->Shutdown()) << "Iteration: " << i;
        framework.reset();
    }
}

TEST_F(CEBFrameworkTest, PauseAndResumeValidateStateTransitions) {
    EXPECT_EQ(EEBFResOk, mFramework->Pause());
    EXPECT_EQ(EEBFResInvalidState, mFramework->Pause());

    EXPECT_EQ(EEBFResOk, mFramework->Resume());
    EXPECT_EQ(EEBFResInvalidState, mFramework->Resume());
}

TEST_F(CEBFrameworkTest, PausedRunHonorsFiniteMainloopTimeout) {
    FrameworkTestEventConsumer consumer;
    ASSERT_EQ(EEBFResOk, mFramework->SubscribeConsumer(&consumer));

    EXPECT_EQ(EEBFResOk, mFramework->SendEvent(CFrameworkTestEvent()));
    ASSERT_EQ(EEBFResOk, mFramework->Pause());

    EXPECT_EQ(EEBFResOk, mFramework->Run(60));
    EXPECT_EQ(0, consumer.EventCount());

    EXPECT_EQ(EEBFResOk, mFramework->Resume());
    EXPECT_EQ(EEBFResOk, mFramework->Run(EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN));
    EXPECT_EQ(1, consumer.EventCount());
}

TEST_F(CEBFrameworkTest,
       RunDoesNotProcessEventsWhilePausedAndResumesAfterResume) {
    FrameworkTestEventConsumer consumer;
    ASSERT_EQ(EEBFResOk, mFramework->SubscribeConsumer(&consumer));

    // Queue work before Run() starts. Paused Run() must wait rather than
    // repeatedly processing the queue or spinning while work is pending.
    EXPECT_EQ(EEBFResOk, mFramework->SendEvent(CFrameworkTestEvent()));
    ASSERT_EQ(EEBFResOk, mFramework->Pause());

    EEBFResult runResult = EEBFResUnknown;
    thread runThread(
        [&]() { runResult = mFramework->Run(EBF_MAINLOOP_TIMEOUT_INFINITE); });

    this_thread::sleep_for(chrono::milliseconds(30));
    EXPECT_EQ(0, consumer.EventCount());

    EXPECT_EQ(EEBFResOk, mFramework->Resume());

    const auto deadline = chrono::steady_clock::now() + chrono::seconds(2);
    while (consumer.EventCount() == 0 &&
           chrono::steady_clock::now() < deadline) {
        this_thread::sleep_for(chrono::milliseconds(1));
    }

    EXPECT_EQ(1, consumer.EventCount());
    EXPECT_EQ(EEBFResOk, mFramework->Abort());
    runThread.join();
    EXPECT_EQ(EEBFResOk, runResult);
}

TEST_F(CEBFrameworkTest,
       PauseInFirstConsumerDefersRemainingConsumersUntilResume) {
    FrameworkPauseTestState state;
    FrameworkPauseTestConsumer firstConsumer(*mFramework, state, true);
    FrameworkPauseTestConsumer secondConsumer(*mFramework, state, false);

    ASSERT_EQ(EEBFResOk, mFramework->SubscribeConsumer(&firstConsumer));
    ASSERT_EQ(EEBFResOk, mFramework->SubscribeConsumer(&secondConsumer));

    EEBFResult runResult = EEBFResUnknown;
    thread runThread(
        [&]() { runResult = mFramework->Run(EBF_MAINLOOP_TIMEOUT_INFINITE); });

    EXPECT_EQ(EEBFResOk, mFramework->SendEvent(CFrameworkTestEvent()));

    bool firstCallbackSeen = false;
    {
        unique_lock<mutex> lock(state.mMtx);
        firstCallbackSeen = state.mCnd.wait_for(
            lock, chrono::seconds(2),
            [&state]() { return state.mFirstCallbackSeen; });
    }

    int secondCallbackCount = 0;
    EEBFResult pauseResult = EEBFResUnknown;
    if (firstCallbackSeen) {
        {
            lock_guard<mutex> lock(state.mMtx);
            secondCallbackCount = state.mSecondCallbackCount;
            pauseResult = state.mPauseResult;
        }

        // The second consumer must not receive the event while the framework
        // is paused by the first consumer's callback.
        EXPECT_EQ(EEBFResOk, pauseResult);
        EXPECT_EQ(0, secondCallbackCount);

        EXPECT_EQ(EEBFResOk, mFramework->Resume());

        unique_lock<mutex> lock(state.mMtx);
        const bool secondCallbackSeen = state.mCnd.wait_for(
            lock, chrono::seconds(2),
            [&state]() { return state.mSecondCallbackCount == 1; });
        EXPECT_TRUE(secondCallbackSeen);
    } else {
        ADD_FAILURE() << "Timed out waiting for the first consumer callback";
    }

    // Always release and join the Run thread, including on timeout paths.
    EXPECT_EQ(EEBFResOk, mFramework->Abort());
    runThread.join();
    EXPECT_EQ(EEBFResOk, runResult);

    {
        lock_guard<mutex> lock(state.mMtx);
        EXPECT_EQ(1, state.mSecondCallbackCount);
    }
}

TEST_F(CEBFrameworkTest, ConsumerSubscriptionValidatesArgumentsAndDuplicates) {
    FrameworkTestEventConsumer consumer;

    EXPECT_EQ(EEBFResInvalidArgument, mFramework->SubscribeConsumer(nullptr));
    EXPECT_EQ(EEBFResOk, mFramework->SubscribeConsumer(&consumer));
    EXPECT_EQ(EEBFResAlreadyExists, mFramework->SubscribeConsumer(&consumer));

    EXPECT_EQ(EEBFResOk, mFramework->UnsubscribeConsumer(&consumer));
    EXPECT_EQ(EEBFResInvalidArgument,
              mFramework->UnsubscribeConsumer(&consumer));

    // A removed consumer can be subscribed again before the next queue cleanup.
    EXPECT_EQ(EEBFResOk, mFramework->SubscribeConsumer(&consumer));
}

TEST_F(CEBFrameworkTest, RunAllProcessesEveryQueuedEvent) {
    FrameworkTestEventConsumer consumer;
    ASSERT_EQ(EEBFResOk, mFramework->SubscribeConsumer(&consumer));

    EXPECT_EQ(EEBFResOk, mFramework->SendEvent(CFrameworkTestEvent()));
    EXPECT_EQ(EEBFResOk, mFramework->SendEvent(CFrameworkTestEvent()));
    EXPECT_FALSE(mFramework->NothingToDo());

    EXPECT_EQ(EEBFResOk, mFramework->Run(EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN));

    EXPECT_EQ(2, consumer.EventCount());
    EXPECT_TRUE(mFramework->NothingToDo());
}

TEST_F(CEBFrameworkTest, RunOneProcessesOnlyOneQueuedEvent) {
    FrameworkTestEventConsumer consumer;
    ASSERT_EQ(EEBFResOk, mFramework->SubscribeConsumer(&consumer));

    EXPECT_EQ(EEBFResOk, mFramework->SendEvent(CFrameworkTestEvent()));
    EXPECT_EQ(EEBFResOk, mFramework->SendEvent(CFrameworkTestEvent()));

    EXPECT_EQ(EEBFResOk, mFramework->Run(EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN));

    EXPECT_EQ(1, consumer.EventCount());
    EXPECT_FALSE(mFramework->NothingToDo());

    EXPECT_EQ(EEBFResOk, mFramework->Run(EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN));

    EXPECT_EQ(2, consumer.EventCount());
    EXPECT_TRUE(mFramework->NothingToDo());
}

TEST_F(CEBFrameworkTest, DataEventDeliversPayloadToConsumer) {
    FrameworkTestOrderUpdatedConsumer consumer;
    ASSERT_EQ(EEBFResOk, mFramework->SubscribeConsumer(&consumer));

    EXPECT_EQ(EEBFResOk, mFramework->SendEvent(
                             CFrameworkTestOrderUpdatedEvent({42, "shipped"})));

    EXPECT_EQ(EEBFResOk, mFramework->Run(EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN));

    ASSERT_EQ(1, consumer.EventCount());
    EXPECT_EQ(42u, consumer.OrderId());
    EXPECT_EQ("shipped", consumer.Status());
}

TEST_F(CEBFrameworkTest, EventCanBeDeliveredToSpecificConsumer) {
    FrameworkTestEventConsumer firstConsumer;
    FrameworkTestEventConsumer secondConsumer;

    ASSERT_EQ(EEBFResOk, mFramework->SubscribeConsumer(&firstConsumer));
    ASSERT_EQ(EEBFResOk, mFramework->SubscribeConsumer(&secondConsumer));

    EXPECT_EQ(EEBFResOk,
              mFramework->SendEvent(CFrameworkTestEvent(&secondConsumer)));
    EXPECT_EQ(EEBFResOk, mFramework->Run(EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN));

    EXPECT_EQ(0, firstConsumer.EventCount());
    EXPECT_EQ(1, secondConsumer.EventCount());
}

TEST_F(CEBFrameworkTest, TimerLifecycleReportsActiveAndMissingTimers) {
    EXPECT_EQ(EEBFResOk, mFramework->StartTimer("framework-ut", 60000, 1));
    EXPECT_TRUE(mFramework->IsTimerActive("framework-ut"));

    EXPECT_EQ(EEBFResAlreadyExists,
              mFramework->StartTimer("framework-ut", 60000, 1));

    EXPECT_EQ(EEBFResOk, mFramework->RestartTimer("framework-ut", 60000, 1));
    EXPECT_EQ(EEBFResOk, mFramework->StopTimer("framework-ut"));
    EXPECT_FALSE(mFramework->IsTimerActive("framework-ut"));
    EXPECT_EQ(EEBFResNoEntity, mFramework->StopTimer("framework-ut"));
}

TEST_F(CEBFrameworkTest, TimerExpirationIsDeliveredAndFiniteRepeatStops) {
    FrameworkTestTimerExpiredConsumer consumer;
    ASSERT_EQ(EEBFResOk, mFramework->SubscribeConsumer(&consumer));

    EXPECT_EQ(EEBFResOk, mFramework->StartTimer("framework-ut-timer", 10, 2));

    // The finite Run() timeout leaves enough time for both expirations,
    // while ensuring that the test does not wait indefinitely.
    EXPECT_EQ(EEBFResOk, mFramework->Run(250));

    EXPECT_EQ(2, consumer.EventCount());
    EXPECT_FALSE(mFramework->IsTimerActive("framework-ut-timer"));
}

TEST_F(CEBFrameworkTest, AsyncTaskIsExecutedAndDrainedDuringShutdown) {
    FrameworkTestAsyncTask task;

    EXPECT_EQ(EEBFResOk, mFramework->ExecAsyncTask(task));
    EXPECT_EQ(EEBFResOk, mFramework->Shutdown());
    EXPECT_TRUE(task.Executed());
}

TEST_F(CEBFrameworkTest, AsyncTaskDeliversTypedResultDataThroughFramework) {
    FrameworkTestAsyncTaskCompletedConsumer consumer;
    ASSERT_EQ(EEBFResOk, mFramework->SubscribeConsumer(&consumer));

    FrameworkTestAsyncTaskWithData task;
    const EEBFResult submitResult = mFramework->ExecAsyncTask(task);
    ASSERT_TRUE(submitResult == EEBFResOk || submitResult == EEBFResPending);

    // Run() processes the completion event posted by the worker after Exec().
    EXPECT_EQ(EEBFResOk, mFramework->Run(500));

    EXPECT_TRUE(task.Executed());
    ASSERT_EQ(1, consumer.EventCount());
    EXPECT_EQ(EEBFResOk, consumer.Result());
    EXPECT_EQ("task result payload", consumer.Message());
    EXPECT_EQ(23u, consumer.ProcessedItems());
}

TEST_F(CEBFrameworkTest, ShutdownIsIdempotentAndRejectsNewWork) {
    EXPECT_EQ(EEBFResOk, mFramework->Shutdown());
    EXPECT_EQ(EEBFResOk, mFramework->Shutdown());

    FrameworkTestEventConsumer consumer;
    EXPECT_EQ(EEBFResInvalidState, mFramework->SubscribeConsumer(&consumer));
    EXPECT_EQ(EEBFResInvalidState,
              mFramework->StartTimer("after-shutdown", 1000, 1));
    EXPECT_EQ(EEBFResInvalidState,
              mFramework->Run(EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN));
    EXPECT_EQ(EEBFResInvalidState,
              mFramework->SendEvent(CFrameworkTestEvent()));
}

TEST(CEBFrameworkWatchdogTest,
     AsyncTaskTimeoutStopsWorkerAndFrameworkContinues) {
    unique_ptr<IEBFramework> framework(
        IEBFramework::Create(EBF_MAINLOOP_TIMEOUT_INFINITE, EBF_NO_WATCHDOG,
                             EEBFLogSeverityMax));
    ASSERT_NE(nullptr, framework.get());

    shared_ptr<FrameworkWatchdogTaskState> taskState =
        make_shared<FrameworkWatchdogTaskState>();
    FrameworkWatchdogAsyncTask task(taskState);
    FrameworkWatchdogAsyncTaskCompletedConsumer completedConsumer;
    FrameworkTestEventConsumer normalEventConsumer;

    ASSERT_EQ(EEBFResOk, framework->SubscribeConsumer(&completedConsumer));
    ASSERT_EQ(EEBFResOk, framework->SubscribeConsumer(&normalEventConsumer));

    thread runThread([&framework]() { framework->Run(); });
    const EEBFResult submitResult = framework->ExecAsyncTask(task);
    EXPECT_TRUE(submitResult == EEBFResOk || submitResult == EEBFResPending);
    if (submitResult != EEBFResOk && submitResult != EEBFResPending) {
        taskState->mRelease = true;
    }

    const auto startDeadline = chrono::steady_clock::now() + chrono::seconds(2);
    while (!taskState->mStarted.load() &&
           chrono::steady_clock::now() < startDeadline) {
        this_thread::sleep_for(chrono::milliseconds(1));
    }
    const bool taskStarted = taskState->mStarted.load();
    if (!taskStarted) {
        taskState->mRelease = true;
        ADD_FAILURE() << "The watchdog task did not start";
    }

    const auto completionDeadline =
        chrono::steady_clock::now() + chrono::seconds(3);
    while (!completedConsumer.Completed() &&
           chrono::steady_clock::now() < completionDeadline) {
        this_thread::sleep_for(chrono::milliseconds(1));
    }

    if (!completedConsumer.Completed()) {
        // Release the task on a broken watchdog path so the test cannot hang.
        taskState->mRelease = true;
        const auto fallbackDeadline =
            chrono::steady_clock::now() + chrono::seconds(2);
        while (!completedConsumer.Completed() &&
               chrono::steady_clock::now() < fallbackDeadline) {
            this_thread::sleep_for(chrono::milliseconds(1));
        }
    }

    EXPECT_TRUE(completedConsumer.Completed());
    if (taskStarted && completedConsumer.Completed()) {
        EXPECT_EQ(EEBFResInvalidState, completedConsumer.Result());
        EXPECT_EQ(EEBFResOk, framework->SendEvent(CFrameworkTestEvent()));
        const auto eventDeadline =
            chrono::steady_clock::now() + chrono::seconds(2);
        while (normalEventConsumer.EventCount() == 0 &&
               chrono::steady_clock::now() < eventDeadline) {
            this_thread::sleep_for(chrono::milliseconds(1));
        }
        EXPECT_EQ(1, normalEventConsumer.EventCount());
    }

    EXPECT_EQ(EEBFResOk, framework->Exit());
    runThread.join();
    EXPECT_EQ(EEBFResOk, framework->UnsubscribeConsumer(&completedConsumer));
    EXPECT_EQ(EEBFResOk, framework->UnsubscribeConsumer(&normalEventConsumer));
    EXPECT_EQ(EEBFResOk, framework->Shutdown());
}

#ifdef EBF_CALL_WATCHDOG_DIRECTLY
TEST(CEBFrameworkWatchdogTest,
     RunTimeoutAllowsRunToRestartOnANewUserThread) {
    unique_ptr<IEBFramework> framework(
        IEBFramework::Create(EBF_MAINLOOP_TIMEOUT_INFINITE, 500,
                             EEBFLogSeverityMax));
    ASSERT_NE(nullptr, framework.get());

    shared_ptr<FrameworkWatchdogRunState> state =
        make_shared<FrameworkWatchdogRunState>();
    FrameworkWatchdogRunConsumer consumer(state);
    ASSERT_EQ(EEBFResOk, framework->SubscribeConsumer(&consumer));
    ASSERT_EQ(EEBFResOk, framework->SendEvent(CFrameworkTestEvent()));

    thread firstRunThread([&framework]() { framework->Run(); });
    const auto callbackDeadline =
        chrono::steady_clock::now() + chrono::seconds(2);
    while (!state->mFirstCallbackEntered.load() &&
           chrono::steady_clock::now() < callbackDeadline) {
        this_thread::sleep_for(chrono::milliseconds(1));
    }

    const bool firstCallbackEntered = state->mFirstCallbackEntered.load();
    if (!firstCallbackEntered) {
        (void)framework->Abort();
        ADD_FAILURE() << "The first Run() callback did not start";
    } else {
        /*
         * A fresh Run(1) is admitted only after the watchdog has stopped the
         * blocked Run() thread and the framework has repaired its registration.
         * Processing one queued event is enough to prove the new thread can run.
         */
        EEBFResult probeResult = EEBFResUnknown;
        const auto probeDeadline =
            chrono::steady_clock::now() + chrono::seconds(2);
        while (probeResult != EEBFResOk &&
               chrono::steady_clock::now() < probeDeadline) {
            thread probeThread([&]() { probeResult = framework->Run(EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN); });
            probeThread.join();
            if (probeResult != EEBFResOk) {
                this_thread::sleep_for(chrono::milliseconds(10));
            }
        }

        if (probeResult != EEBFResOk) {
            state->mReleaseFirstCallback = true;
            (void)framework->Abort();
            ADD_FAILURE() << "A new Run() thread was rejected after watchdog timeout: "
                          << StrEEBFResult(probeResult);
        } else {
            EEBFResult secondRunResult = EEBFResUnknown;
            thread secondRunThread(
                [&]() { secondRunResult = framework->Run(); });
            const EEBFResult secondEventResult =
                framework->SendEvent(CFrameworkTestEvent());
            EXPECT_EQ(EEBFResOk, secondEventResult);

            const auto secondCallbackDeadline =
                chrono::steady_clock::now() + chrono::seconds(2);
            while (!state->mSecondCallbackProcessed.load() &&
                   chrono::steady_clock::now() < secondCallbackDeadline) {
                this_thread::sleep_for(chrono::milliseconds(1));
            }
            EXPECT_TRUE(state->mSecondCallbackProcessed.load());

            EXPECT_EQ(EEBFResOk, framework->Exit());
            secondRunThread.join();
            EXPECT_EQ(EEBFResOk, secondRunResult);
        }
    }

    firstRunThread.join();
    EXPECT_EQ(EEBFResOk, framework->UnsubscribeConsumer(&consumer));
    EXPECT_EQ(EEBFResOk, framework->Shutdown());
}
#endif

TEST(EBFGeneralTest, EnumNameLookupFunctionsReturnStableNames) {
    EXPECT_STREQ("EEBFResOk", StrEEBFResult(EEBFResOk));
    EXPECT_STREQ("EEBFResMax", StrEEBFResult(EEBFResMax));
    EXPECT_STREQ("EEBFResMax", StrEEBFResult(static_cast<EEBFResult>(-1)));

    EXPECT_STREQ("EEBFTaskPriNormal", StrEEBFTaskPriority(EEBFTaskPriNormal));
    EXPECT_STREQ("EEBFTaskPriMax", StrEEBFTaskPriority(EEBFTaskPriMax));
    EXPECT_STREQ("EEBFTaskPriMax",
                 StrEEBFTaskPriority(static_cast<EEBFTaskPriority>(-1)));
}

}  // namespace
