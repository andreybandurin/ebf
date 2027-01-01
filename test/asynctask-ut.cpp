/*
 * asynctask-ut.cpp - Unit tests for CEBFAsyncTaskProcessor and
 * CEBFAsyncTaskThread Copyright (C) 2026 Andrey Bandurin
 * <Andrey.Bandurin@gmail.com>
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
#include <string>
#include <thread>
#include <vector>

#include "CEBFAsyncTaskProcessor.hpp"
#include "CEBFAsyncTaskThread.hpp"
#include "CEBFShutdownWaitContext.hpp"
#include "IEBFAsyncTask.hpp"
#include "IEBFAsyncTaskProcessor.hpp"
#include "IEBFShutdownParticipant.hpp"
#include "IEBFramework.hpp"
#include "IEBFrameworkInternal.hpp"
#include "TEBFAsyncTaskEvent.hpp"

namespace {

using namespace std;
using namespace std::chrono;
using namespace ebf;

/*
 * Shared state allows the test thread to observe and, when required, release
 * user code running on an AsyncTask worker.
 */
class AsyncTaskState {
public:
    explicit AsyncTaskState(bool aWaitForRelease = false)
        : mStarted(false), mFinished(false), mReleased(!aWaitForRelease) {}

    EEBFResult Run() {
        unique_lock<mutex> lock(mMtx);

        mStarted = true;
        mCnd.notify_all();

        mCnd.wait(lock, [this]() { return mReleased; });

        mFinished = true;
        mCnd.notify_all();

        return mResultToReturn;
    }

    bool WaitStarted(milliseconds aTimeout = seconds(2)) {
        unique_lock<mutex> lock(mMtx);

        return mCnd.wait_for(lock, aTimeout, [this]() { return mStarted; });
    }

    bool WaitFinished(milliseconds aTimeout = seconds(2)) {
        unique_lock<mutex> lock(mMtx);

        return mCnd.wait_for(lock, aTimeout, [this]() { return mFinished; });
    }

    void Release(EEBFResult aResult = EEBFResOk) {
        lock_guard<mutex> lock(mMtx);
        (void)lock;

        mResultToReturn = aResult;
        mReleased = true;
        mCnd.notify_all();
    }

private:
    mutex mMtx;
    condition_variable mCnd;
    bool mStarted;
    bool mFinished;
    bool mReleased;
    EEBFResult mResultToReturn = EEBFResOk;
};

struct AsyncTaskResultData {
    string mMessage;
    uint32_t mProcessedItems;
};

EBF_DECLARE_ASYNC_TASK_DATA_EVENT(CAsyncTaskTestDataEvent,
                                  IAsyncTaskTestDataEventConsumer,
                                  AsyncTaskResultData)

class TestAsyncTask : public IEBFAsyncTask {
public:
    TestAsyncTask(const string& aName, const shared_ptr<AsyncTaskState>& aState,
                  EEBFTaskPriority aPriority = EEBFTaskPriNormal)
        : IEBFAsyncTask(aName, aPriority, EBF_NO_WATCHDOG), mState(aState) {}

    EEBFResult Exec(IEBFramework&) override { return mState->Run(); }

    shared_ptr<IEBFAsyncTask> Clone() const override {
        return make_shared<TestAsyncTask>(*this);
    }

private:
    shared_ptr<AsyncTaskState> mState;
};

static bool waitForWorkerState(CEBFAsyncTaskThread& aWorker,
                               CEBFAsyncTaskThread::EATState aState) {
    const auto deadline = steady_clock::now() + seconds(2);

    while (aWorker.State() != aState && steady_clock::now() < deadline) {
        this_thread::yield();
    }

    return aWorker.State() == aState;
}

class AsyncTaskCompletedConsumer : public IEBFEventConsumer {
public:
    explicit AsyncTaskCompletedConsumer(IEBFramework& aFramework)
        : IEBFEventConsumer("AsyncTaskCompletedConsumer")
        , mFramework(aFramework)
        , mEventCount(0)
        , mLastResult(EEBFResUnknown) {
        mSubscribeResult = mFramework.SubscribeConsumer(this);
    }

    ~AsyncTaskCompletedConsumer() override {
        mFramework.UnsubscribeConsumer(this);
    }

    void HandleEvent(const IEBFEvent& aEvent) override {
        try {
            const auto& aTaskCompletedEvent =
                dynamic_cast<const IEBFAsyncTaskEvent&>(aEvent);
            lock_guard<mutex> lock(mMtx);
            (void)lock;

            ++mEventCount;
            mLastName = aTaskCompletedEvent.Name();
            mLastResult = aTaskCompletedEvent.Result();
            mCnd.notify_all();
        } catch (...) {}
    }

    EEBFResult SubscribeResult() const { return mSubscribeResult; }

    int EventCount() const {
        lock_guard<mutex> lock(mMtx);
        (void)lock;

        return mEventCount;
    }

    EEBFResult LastResult() const {
        lock_guard<mutex> lock(mMtx);
        (void)lock;

        return mLastResult;
    }

    string LastName() const {
        lock_guard<mutex> lock(mMtx);
        (void)lock;

        return mLastName;
    }

private:
    IEBFramework& mFramework;
    EEBFResult mSubscribeResult = EEBFResUnknown;
    mutable mutex mMtx;
    condition_variable mCnd;
    int mEventCount;
    EEBFResult mLastResult;
    string mLastName;
};

/*
 * The processor is instantiated independently from CEBFramework. The
 * framework provides event delivery, watchdog and thread-registration
 * services. Shutdown is performed explicitly before either object is
 * destroyed, and the standalone processor is destroyed first.
 */
class CEBFAsyncTaskTest : public ::testing::Test {
protected:
    void SetUp() override {
        mFramework.reset(IEBFramework::Create(EBF_MAINLOOP_TIMEOUT_INFINITE,
                                              EBF_NO_WATCHDOG,
                                              EEBFLogSeverityMax));
        ASSERT_NE(nullptr, mFramework.get());

        mFrameworkInternal =
            dynamic_cast<IEBFrameworkInternal*>(mFramework.get());
        ASSERT_NE(nullptr, mFrameworkInternal);

        mProcessor.reset(IEBFAsyncTaskProcessor::Create(*mFrameworkInternal));
        ASSERT_NE(nullptr, mProcessor.get());

        mShutdownParticipant =
            dynamic_cast<IEBFShutdownParticipant*>(mProcessor.get());
        ASSERT_NE(nullptr, mShutdownParticipant);
    }

    void TearDown() override {
        shutdownProcessor();
        mProcessor.reset();
        mFramework.reset();
    }

    void shutdownProcessor() {
        if (mShutdownParticipant && !mShutdownFinalized) {
            if (!mShutdownPrepared) {
                EXPECT_EQ(EEBFResOk,
                          mShutdownParticipant->PrepareShutdown(EBF_SF_NONE));
                mShutdownPrepared = true;
            }

            EXPECT_EQ(EEBFResOk, mShutdownParticipant->StartShutdown());

            shared_ptr<CEBFShutdownWaitContext> context =
                make_shared<CEBFShutdownWaitContext>();
            EXPECT_EQ(EEBFResOk,
                      mShutdownParticipant->WaitForShutdownComplete(context));
            EXPECT_EQ(EEBFResOk, context->Wait());
            EXPECT_EQ(EEBFResOk, mShutdownParticipant->FinalizeShutdown());
            mShutdownFinalized = true;
        }
    }

    unique_ptr<IEBFramework> mFramework;
    IEBFrameworkInternal* mFrameworkInternal = nullptr;
    unique_ptr<IEBFAsyncTaskProcessor> mProcessor;
    IEBFShutdownParticipant* mShutdownParticipant = nullptr;
    bool mShutdownPrepared = false;
    bool mShutdownFinalized = false;
};

TEST_F(CEBFAsyncTaskTest, ProcessorExecutesTaskAndPublishesCompletion) {
    AsyncTaskCompletedConsumer consumer(*mFramework);
    ASSERT_EQ(EEBFResOk, consumer.SubscribeResult());

    shared_ptr<AsyncTaskState> state = make_shared<AsyncTaskState>();
    shared_ptr<IEBFAsyncTask> task =
        make_shared<TestAsyncTask>("processor-completion", state);

    EXPECT_EQ(EEBFResOk, mProcessor->ExecAsyncTask(task));
    ASSERT_TRUE(state->WaitFinished());

    // Completion notifications are delivered through the framework event
    // queue, independently from the worker's execution thread.
    EXPECT_EQ(EEBFResOk, mFramework->Run(500));
    EXPECT_GE(consumer.EventCount(), 1);
    EXPECT_EQ("processor-completion", consumer.LastName());
    EXPECT_EQ(EEBFResOk, consumer.LastResult());
}

TEST_F(CEBFAsyncTaskTest, AsyncTaskDataEventClonePreservesTypedPayload) {
    AsyncTaskResultData data = {"processed", 17u};
    CAsyncTaskTestDataEvent event("data-event-task", EEBFResOk, data);

    shared_ptr<IEBFEvent> clonedEvent = event.Clone();
    ASSERT_NE(nullptr, clonedEvent.get());

    const CAsyncTaskTestDataEvent* cloned =
        dynamic_cast<const CAsyncTaskTestDataEvent*>(clonedEvent.get());
    ASSERT_NE(nullptr, cloned);

    EXPECT_EQ("data-event-task", cloned->Name());
    EXPECT_EQ(EEBFResOk, cloned->Result());
    EXPECT_EQ("processed", cloned->Data().mMessage);
    EXPECT_EQ(17u, cloned->Data().mProcessedItems);
}

TEST_F(CEBFAsyncTaskTest, ProcessorRejectsDuplicateTaskWhileItIsRunning) {
    shared_ptr<AsyncTaskState> state = make_shared<AsyncTaskState>(true);
    shared_ptr<IEBFAsyncTask> task =
        make_shared<TestAsyncTask>("processor-duplicate", state);

    EXPECT_EQ(EEBFResOk, mProcessor->ExecAsyncTask(task));
    ASSERT_TRUE(state->WaitStarted());

    EXPECT_EQ(EEBFResAlreadyExists, mProcessor->ExecAsyncTask(task));

    state->Release();
    ASSERT_TRUE(state->WaitFinished());
}

TEST_F(CEBFAsyncTaskTest, ProcessorAcceptsFastTasksWithoutAdmissionRace) {
    const int taskCount = 32;
    vector<shared_ptr<AsyncTaskState>> states;
    states.reserve(taskCount);

    for (int i = 0; i < taskCount; ++i) {
        shared_ptr<AsyncTaskState> state = make_shared<AsyncTaskState>();
        shared_ptr<IEBFAsyncTask> task =
            make_shared<TestAsyncTask>("processor-fast-" + to_string(i), state);

        const EEBFResult result = mProcessor->ExecAsyncTask(task);
        EXPECT_TRUE(result == EEBFResOk || result == EEBFResPending)
            << "Task " << i << " returned " << result;
        states.push_back(state);
    }

    for (const auto& state : states) {
        EXPECT_TRUE(state->WaitFinished());
    }
}

TEST_F(CEBFAsyncTaskTest, ProcessorRejectsNewTasksAfterShutdownPreparation) {
    ASSERT_EQ(EEBFResOk, mShutdownParticipant->PrepareShutdown(EBF_SF_NONE));
    mShutdownPrepared = true;

    shared_ptr<IEBFAsyncTask> task = make_shared<TestAsyncTask>(
        "processor-after-prepare", make_shared<AsyncTaskState>());

    EXPECT_EQ(EEBFResInvalidState, mProcessor->ExecAsyncTask(task));
}

/*
 * CEBFAsyncTaskThread is tested independently from the processor's pool.
 * It still uses the real processor for completion callbacks and the real
 * framework for worker registration and notifications.
 */
TEST_F(CEBFAsyncTaskTest, WorkerExecutesTaskAndCanBeStoppedAndJoined) {
    CEBFAsyncTaskThread worker(
        *mFrameworkInternal,
        dynamic_cast<CEBFAsyncTaskProcessor&>(*mProcessor));
    ASSERT_EQ(CEBFAsyncTaskThread::EATStateEmpty, worker.State());

    shared_ptr<AsyncTaskState> state = make_shared<AsyncTaskState>();
    shared_ptr<IEBFAsyncTask> task =
        make_shared<TestAsyncTask>("worker-direct", state);

    EXPECT_EQ(EEBFResOk, worker.Exec(task));
    ASSERT_TRUE(state->WaitFinished());
    ASSERT_TRUE(waitForWorkerState(worker, CEBFAsyncTaskThread::EATStateEmpty));

    EXPECT_EQ(CEBFAsyncTaskThread::EATStateEmpty, worker.State());
    EXPECT_EQ(
        "",
        worker.Name());  // The task reference is cleared after completion.

    worker.RequestExit();
    worker.WaitForExit();
    worker.Join();

    EXPECT_TRUE(worker.IsExited());
    EXPECT_EQ(CEBFAsyncTaskThread::EATStateExited, worker.State());
}

TEST_F(CEBFAsyncTaskTest, WorkerRejectsSecondTaskUntilCurrentTaskCompletes) {
    CEBFAsyncTaskThread worker(
        *mFrameworkInternal,
        dynamic_cast<CEBFAsyncTaskProcessor&>(*mProcessor));

    shared_ptr<AsyncTaskState> state = make_shared<AsyncTaskState>(true);
    shared_ptr<IEBFAsyncTask> task =
        make_shared<TestAsyncTask>("worker-busy", state);

    EXPECT_EQ(EEBFResOk, worker.Exec(task));
    ASSERT_TRUE(state->WaitStarted());

    shared_ptr<IEBFAsyncTask> secondTask = make_shared<TestAsyncTask>(
        "worker-second", make_shared<AsyncTaskState>());
    EXPECT_EQ(EEBFResInvalidState, worker.Exec(secondTask));

    state->Release();
    ASSERT_TRUE(state->WaitFinished());

    worker.RequestExit();
    worker.WaitForExit();
    worker.Join();
}

}  // namespace
