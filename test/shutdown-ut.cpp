/*
 * shutdown-ut.cpp - Unit tests for implicit and coordinated EBF shutdown
 * Copyright (C) 2027 Andrey Bandurin <Andrey.Bandurin@gmail.com>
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
#include <memory>
#include <mutex>
#include <thread>

#include "IEBFAsyncTask.hpp"
#include "IEBFramework.hpp"
#include "TEBFEvent.hpp"

namespace {

using namespace std;
using namespace std::chrono;
using namespace ebf;

EBF_DECLARE_EVENT(CShutdownTestEvent, IShutdownTestEventConsumer)

class ShutdownTestEventConsumer : public IShutdownTestEventConsumer {
public:
    void HandleEvent(const CShutdownTestEvent&) override { ++mEventCount; }

    int EventCount() const { return mEventCount.load(); }

private:
    atomic<int> mEventCount{0};
};

class ShutdownTestState {
public:
    EEBFResult Run() {
        unique_lock<mutex> lock(mMtx);
        mStarted = true;
        mCnd.notify_all();
        mCnd.wait(lock, [this]() { return mReleased; });
        mFinished = true;
        mCnd.notify_all();
        return EEBFResOk;
    }

    bool WaitStarted(milliseconds aTimeout = seconds(2)) {
        unique_lock<mutex> lock(mMtx);
        return mCnd.wait_for(lock, aTimeout, [this]() { return mStarted; });
    }

    bool WaitFinished(milliseconds aTimeout = seconds(2)) {
        unique_lock<mutex> lock(mMtx);
        return mCnd.wait_for(lock, aTimeout, [this]() { return mFinished; });
    }

    void Release() {
        lock_guard<mutex> lock(mMtx);
        mReleased = true;
        mCnd.notify_all();
    }

private:
    mutex mMtx;
    condition_variable mCnd;
    bool mStarted = false;
    bool mReleased = false;
    bool mFinished = false;
};

class BlockingShutdownEventConsumer : public IShutdownTestEventConsumer {
public:
    void HandleEvent(const CShutdownTestEvent&) override {
        unique_lock<mutex> lock(mMtx);
        mStarted = true;
        mCnd.notify_all();
        mCnd.wait(lock, [this]() { return mReleased; });
    }

    bool WaitStarted(milliseconds aTimeout = seconds(2)) {
        unique_lock<mutex> lock(mMtx);
        return mCnd.wait_for(lock, aTimeout, [this]() { return mStarted; });
    }

    void Release() {
        lock_guard<mutex> lock(mMtx);
        mReleased = true;
        mCnd.notify_all();
    }

private:
    mutex mMtx;
    condition_variable mCnd;
    bool mStarted = false;
    bool mReleased = false;
};

class ShutdownTestAsyncTask : public IEBFAsyncTask {
public:
    explicit ShutdownTestAsyncTask(const shared_ptr<ShutdownTestState>& aState)
        : IEBFAsyncTask("shutdown-ut-task", EEBFTaskPriNormal, EBF_NO_WATCHDOG)
        , mState(aState) {}

    EEBFResult Exec(IEBFramework&) override { return mState->Run(); }

    shared_ptr<IEBFAsyncTask> Clone() const override {
        return make_shared<ShutdownTestAsyncTask>(*this);
    }

private:
    shared_ptr<ShutdownTestState> mState;
};

struct ConsumerShutdownState {
    mutex mMtx;
    condition_variable mCnd;
    bool mShutdownCalled = false;
    EEBFResult mShutdownResult = EEBFResUnknown;
};

struct ShutdownPolicyState {
    EEBFResult mInitialResult = EEBFResUnknown;
    EEBFResult mWeakenedResult = EEBFResUnknown;
};

class ShutdownPolicyConsumer : public IShutdownTestEventConsumer {
public:
    ShutdownPolicyConsumer(IEBFramework& aFramework, ShutdownPolicyState& aState)
        : mFramework(aFramework), mState(aState) {}

    void HandleEvent(const CShutdownTestEvent&) override {
        mState.mInitialResult =
            mFramework.Shutdown(EBF_SF_CANCEL_PENDING_ASYNC_TASK);
        mState.mWeakenedResult = mFramework.Shutdown(EBF_SF_NONE);
    }

private:
    IEBFramework& mFramework;
    ShutdownPolicyState& mState;
};

class ShutdownFromConsumer : public IShutdownTestEventConsumer {
public:
    ShutdownFromConsumer(IEBFramework& aFramework,
                        ConsumerShutdownState& aState)
        : mFramework(aFramework), mState(aState) {}

    void HandleEvent(const CShutdownTestEvent&) override {
        const EEBFResult result = mFramework.Shutdown();
        {
            lock_guard<mutex> lock(mState.mMtx);
            mState.mShutdownResult = result;
            mState.mShutdownCalled = true;
        }
        mState.mCnd.notify_all();
    }

private:
    IEBFramework& mFramework;
    ConsumerShutdownState& mState;
};

static unique_ptr<IEBFramework> createFramework() {
    return unique_ptr<IEBFramework>(
        IEBFramework::Create(EBF_MAINLOOP_TIMEOUT_INFINITE, EBF_NO_WATCHDOG,
                             EEBFLogSeverityMax));
}

TEST(CEBFShutdownImplicitTest, DestructorStopsActiveTimer) {
    unique_ptr<IEBFramework> framework = createFramework();
    ASSERT_NE(nullptr, framework.get());

    ASSERT_EQ(EEBFResOk, framework->StartTimer("shutdown-ut-timer", 60000, 1));
    ASSERT_TRUE(framework->IsTimerActive("shutdown-ut-timer"));

    framework.reset();
    SUCCEED();
}

TEST(CEBFShutdownImplicitTest, DestructorStopsPausedRunWithQueuedEvents) {
    unique_ptr<IEBFramework> framework = createFramework();
    ASSERT_NE(nullptr, framework.get());

    BlockingShutdownEventConsumer blockingConsumer;
    ShutdownTestEventConsumer queuedConsumer;
    ASSERT_EQ(EEBFResOk, framework->SubscribeConsumer(&blockingConsumer));
    ASSERT_EQ(EEBFResOk, framework->SubscribeConsumer(&queuedConsumer));

    EEBFResult runResult = EEBFResUnknown;
    IEBFramework* frameworkPtr = framework.get();
    thread runThread([&]() {
        runResult = frameworkPtr->Run(EBF_MAINLOOP_TIMEOUT_INFINITE);
    });

    const EEBFResult firstSendResult =
        framework->SendEvent(CShutdownTestEvent());
    if (firstSendResult != EEBFResOk ||
        !blockingConsumer.WaitStarted()) {
        ADD_FAILURE() << "Run() did not enter the blocking consumer";
        framework->Abort();
        runThread.join();
        return;
    }

    const EEBFResult pauseResult = framework->Pause();
    if (pauseResult != EEBFResOk) {
        ADD_FAILURE() << "Cannot pause framework while Run callback is active";
        blockingConsumer.Release();
        framework->Abort();
        runThread.join();
        return;
    }
    const EEBFResult queuedSendResult =
        framework->SendEvent(CShutdownTestEvent());
    if (queuedSendResult != EEBFResOk) {
        ADD_FAILURE() << "Cannot queue event while Run() is paused";
    }

    thread releaseThread([&blockingConsumer]() {
        this_thread::sleep_for(milliseconds(50));
        blockingConsumer.Release();
    });

    framework.reset();
    releaseThread.join();
    runThread.join();

    EXPECT_EQ(EEBFResOk, runResult);
    EXPECT_EQ(0, queuedConsumer.EventCount());
}

TEST(CEBFShutdownImplicitTest, DestructorDrainsRunTimerAsyncTaskAndQueuedEvents) {
    unique_ptr<IEBFramework> framework = createFramework();
    ASSERT_NE(nullptr, framework.get());

    BlockingShutdownEventConsumer blockingConsumer;
    ShutdownTestEventConsumer queuedConsumer;
    ASSERT_EQ(EEBFResOk, framework->SubscribeConsumer(&blockingConsumer));
    ASSERT_EQ(EEBFResOk, framework->SubscribeConsumer(&queuedConsumer));
    ASSERT_EQ(EEBFResOk, framework->StartTimer("shutdown-ut-run-timer", 60000, 1));

    EEBFResult runResult = EEBFResUnknown;
    IEBFramework* frameworkPtr = framework.get();
    thread runThread([&]() {
        runResult = frameworkPtr->Run(EBF_MAINLOOP_TIMEOUT_INFINITE);
    });

    const EEBFResult firstSendResult =
        framework->SendEvent(CShutdownTestEvent());
    if (firstSendResult != EEBFResOk ||
        !blockingConsumer.WaitStarted()) {
        ADD_FAILURE() << "Run() did not enter the blocking consumer";
        framework->Abort();
        runThread.join();
        return;
    }

    shared_ptr<ShutdownTestState> taskState = make_shared<ShutdownTestState>();
    ShutdownTestAsyncTask task(taskState);
    const EEBFResult taskResult = framework->ExecAsyncTask(task);
    if (taskResult != EEBFResOk || !taskState->WaitStarted()) {
        ADD_FAILURE() << "AsyncTask did not start";
        blockingConsumer.Release();
        framework->Abort();
        runThread.join();
        return;
    }

    // The active Run callback and AsyncTask are released independently while
    // destruction waits for both execution contexts to leave the framework.
    thread releaseThread([&]() {
        this_thread::sleep_for(milliseconds(50));
        blockingConsumer.Release();
        taskState->Release();
    });

    const EEBFResult queuedSendResult =
        framework->SendEvent(CShutdownTestEvent());
    if (queuedSendResult != EEBFResOk) {
        ADD_FAILURE() << "Cannot queue event behind active Run callback";
    }
    framework.reset();

    releaseThread.join();
    runThread.join();

    EXPECT_EQ(EEBFResOk, runResult);
    EXPECT_TRUE(taskState->WaitFinished());
    EXPECT_EQ(0, queuedConsumer.EventCount());
}

TEST(CEBFShutdownImplicitTest, DestructorDiscardsQueuedEvents) {
    unique_ptr<IEBFramework> framework = createFramework();
    ASSERT_NE(nullptr, framework.get());

    ShutdownTestEventConsumer consumer;
    ASSERT_EQ(EEBFResOk, framework->SubscribeConsumer(&consumer));
    ASSERT_EQ(EEBFResOk, framework->SendEvent(CShutdownTestEvent()));
    ASSERT_FALSE(framework->NothingToDo());

    framework.reset();

    EXPECT_EQ(0, consumer.EventCount());
}

TEST(CEBFShutdownImplicitTest, DestructorWaitsForRunningAsyncTask) {
    unique_ptr<IEBFramework> framework = createFramework();
    ASSERT_NE(nullptr, framework.get());

    shared_ptr<ShutdownTestState> state = make_shared<ShutdownTestState>();
    ShutdownTestAsyncTask task(state);
    ASSERT_EQ(EEBFResOk, framework->ExecAsyncTask(task));
    ASSERT_TRUE(state->WaitStarted());

    // Release the task from another thread while the destructor waits for it.
    thread releaseThread([state]() {
        this_thread::sleep_for(milliseconds(50));
        state->Release();
    });

    framework.reset();
    releaseThread.join();

    EXPECT_TRUE(state->WaitFinished());
}

TEST(CEBFShutdownImplicitTest, DestructorDrainsCombinedActiveComponents) {
    unique_ptr<IEBFramework> framework = createFramework();
    ASSERT_NE(nullptr, framework.get());

    ShutdownTestEventConsumer consumer;
    ASSERT_EQ(EEBFResOk, framework->SubscribeConsumer(&consumer));
    ASSERT_EQ(EEBFResOk, framework->StartTimer("shutdown-ut-combined", 60000, 1));
    ASSERT_EQ(EEBFResOk, framework->SendEvent(CShutdownTestEvent()));

    shared_ptr<ShutdownTestState> state = make_shared<ShutdownTestState>();
    ShutdownTestAsyncTask task(state);
    ASSERT_EQ(EEBFResOk, framework->ExecAsyncTask(task));
    ASSERT_TRUE(state->WaitStarted());

    thread releaseThread([state]() {
        this_thread::sleep_for(milliseconds(50));
        state->Release();
    });

    framework.reset();
    releaseThread.join();

    EXPECT_TRUE(state->WaitFinished());
    EXPECT_EQ(0, consumer.EventCount());
}

TEST(CEBFShutdownImplicitTest, DestructorCompletesShutdownStartedByConsumer) {
    unique_ptr<IEBFramework> framework = createFramework();
    ASSERT_NE(nullptr, framework.get());

    ConsumerShutdownState state;
    ShutdownFromConsumer consumer(*framework, state);
    ASSERT_EQ(EEBFResOk, framework->SubscribeConsumer(&consumer));

    EEBFResult runResult = EEBFResUnknown;
    IEBFramework* frameworkPtr = framework.get();
    thread runThread([&]() {
        runResult = frameworkPtr->Run(EBF_MAINLOOP_TIMEOUT_INFINITE);
    });

    const EEBFResult sendResult = framework->SendEvent(CShutdownTestEvent());
    if (sendResult != EEBFResOk) {
        ADD_FAILURE() << "Cannot queue shutdown-triggering event: "
                      << sendResult;
        framework->Abort();
        runThread.join();
        return;
    }

    bool shutdownCalled = false;
    EEBFResult shutdownResult = EEBFResUnknown;
    {
        unique_lock<mutex> lock(state.mMtx);
        shutdownCalled = state.mCnd.wait_for(
            lock, seconds(2), [&state]() { return state.mShutdownCalled; });
        shutdownResult = state.mShutdownResult;
    }

    // Shutdown from the consumer is deferred. Run() must leave its callback
    // and unregister its thread before the coordinator can finalize.
    if (!shutdownCalled) {
        ADD_FAILURE() << "Consumer did not start shutdown";
        framework->Abort();
    }

    // Destroy while the consumer-started shutdown is still active. The
    // destructor must join the existing procedure rather than start another.
    framework.reset();
    runThread.join();
    EXPECT_EQ(EEBFResOk, runResult);
    EXPECT_EQ(EEBFResPending, shutdownResult);
}

TEST(CEBFShutdownPolicyTest, RejectsUnknownPolicyFlags) {
    unique_ptr<IEBFramework> framework = createFramework();
    ASSERT_NE(nullptr, framework.get());

    EXPECT_EQ(EEBFResInvalidArgument, framework->Shutdown(0x80000000u));
}

TEST(CEBFShutdownPolicyTest, RejectsPolicyWeakeningDuringShutdown) {
    unique_ptr<IEBFramework> framework = createFramework();
    ASSERT_NE(nullptr, framework.get());

    ShutdownPolicyState state;
    ShutdownPolicyConsumer consumer(*framework, state);
    ASSERT_EQ(EEBFResOk, framework->SubscribeConsumer(&consumer));

    EEBFResult runResult = EEBFResUnknown;
    IEBFramework* frameworkPtr = framework.get();
    thread runThread([&]() {
        runResult = frameworkPtr->Run(EBF_MAINLOOP_TIMEOUT_INFINITE);
    });

    const EEBFResult sendResult = framework->SendEvent(CShutdownTestEvent());
    if (sendResult != EEBFResOk) {
        ADD_FAILURE() << "Cannot queue shutdown policy event";
        framework->Abort();
        runThread.join();
        return;
    }

    runThread.join();
    EXPECT_EQ(EEBFResOk, runResult);
    EXPECT_EQ(EEBFResPending, state.mInitialResult);
    EXPECT_EQ(EEBFResInvalidArgument, state.mWeakenedResult);
    framework.reset();
}

TEST(CEBFShutdownConcurrencyTest, ConcurrentCallersWaitForSameCompletion) {
    unique_ptr<IEBFramework> framework = createFramework();
    ASSERT_NE(nullptr, framework.get());

    shared_ptr<ShutdownTestState> state = make_shared<ShutdownTestState>();
    ShutdownTestAsyncTask task(state);
    ASSERT_EQ(EEBFResOk, framework->ExecAsyncTask(task));
    ASSERT_TRUE(state->WaitStarted());

    EEBFResult firstResult = EEBFResUnknown;
    EEBFResult secondResult = EEBFResUnknown;
    IEBFramework* frameworkPtr = framework.get();
    thread firstShutdown([&]() { firstResult = frameworkPtr->Shutdown(); });
    thread secondShutdown([&]() { secondResult = frameworkPtr->Shutdown(); });

    this_thread::sleep_for(milliseconds(50));
    state->Release();

    firstShutdown.join();
    secondShutdown.join();

    EXPECT_EQ(EEBFResOk, firstResult);
    EXPECT_EQ(EEBFResOk, secondResult);
    framework.reset();
}

TEST(CEBFShutdownImplicitTest, DestructorAfterExplicitShutdownIsIdempotent) {
    unique_ptr<IEBFramework> framework = createFramework();
    ASSERT_NE(nullptr, framework.get());

    ASSERT_EQ(EEBFResOk, framework->Shutdown());
    EXPECT_EQ(EEBFResOk, framework->Shutdown());
    framework.reset();
    SUCCEED();
}

}  // namespace
