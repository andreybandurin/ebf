/*
 * timer-ut.cpp - Unit tests for CEBFTimer and CEBFTimerMgr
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

#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "CEBFShutdownWaitContext.hpp"
#include "CEBFTimer.hpp"
#include "CEBFTimerMgr.hpp"
#include "IEBFShutdownParticipant.hpp"
#include "IEBFTimerMgr.hpp"
#include "IEBFramework.hpp"
#include "IEBFrameworkInternal.hpp"
#include "TEBFTimerEvent.hpp"

namespace {

using namespace std;
using namespace std::chrono;
using namespace ebf;

/*
 * CEBFTimer is a value type, so its state transitions can be tested without
 * creating a framework or starting a worker thread.
 */
TEST(CEBFTimerTest, ConstructorInitializesTimerState) {
    const auto before = steady_clock::now();
    CEBFTimer timer("timer-ut", 100, 2);
    const auto after = steady_clock::now();

    EXPECT_EQ("timer-ut", timer.Name());
    EXPECT_EQ(100u, timer.Timeout());
    EXPECT_EQ(2, timer.Repeat());
    EXPECT_TRUE(timer.IsActive());
    EXPECT_GE(timer.EndTime(), before + milliseconds(100));
    EXPECT_LE(timer.EndTime(), after + milliseconds(100));
    EXPECT_GE(timer.RemainingTime(), milliseconds(0));
    EXPECT_LE(timer.RemainingTime(), milliseconds(100));
}

TEST(CEBFTimerTest, CompleteDecrementsFiniteRepeatCount) {
    CEBFTimer timer("finite", 100, 2);
    const auto firstEndTime = timer.EndTime();

    timer.Complete();

    EXPECT_EQ(1, timer.Repeat());
    EXPECT_TRUE(timer.IsActive());
    EXPECT_GT(timer.EndTime(), firstEndTime);

    const auto secondEndTime = timer.EndTime();
    timer.Complete();

    EXPECT_EQ(0, timer.Repeat());
    EXPECT_FALSE(timer.IsActive());
    EXPECT_GT(timer.EndTime(), secondEndTime);
}

TEST(CEBFTimerTest, InfiniteTimerRemainsActiveAfterCompletion) {
    CEBFTimer timer("infinite", 100, EBF_TIMER_REPEAT_INFINITY);
    const auto firstEndTime = timer.EndTime();

    timer.Complete();

    EXPECT_EQ(EBF_TIMER_REPEAT_INFINITY, timer.Repeat());
    EXPECT_TRUE(timer.IsActive());
    EXPECT_GT(timer.EndTime(), firstEndTime);
}

TEST(CEBFTimerTest, RestartReplacesTimeoutAndRepeatCount) {
    CEBFTimer timer("restart", 100, 1);
    timer.Complete();
    ASSERT_FALSE(timer.IsActive());

    const auto previousEndTime = timer.EndTime();
    EXPECT_EQ(EEBFResOk, timer.Restart(250, 3));

    EXPECT_EQ("restart", timer.Name());
    EXPECT_EQ(250u, timer.Timeout());
    EXPECT_EQ(3, timer.Repeat());
    EXPECT_TRUE(timer.IsActive());
    EXPECT_GT(timer.EndTime(), previousEndTime);
    EXPECT_LE(timer.RemainingTime(), milliseconds(250));
}

TEST(CEBFTimerTest, ZeroRepeatTimerIsInactive) {
    CEBFTimer timer("inactive", 100, 0);

    EXPECT_FALSE(timer.IsActive());
    EXPECT_EQ(0, timer.Repeat());

    timer.Complete();
    EXPECT_FALSE(timer.IsActive());
    EXPECT_EQ(0, timer.Repeat());
}

/*
 * The manager is created independently and tested through IEBFTimerMgr.
 * The framework supplies the internal notification/event services used by
 * the manager. Members are destroyed in reverse order so the standalone
 * manager always stops before its framework dependency is destroyed.
 */
class CEBFTimerMgrTest : public ::testing::Test {
protected:
    void SetUp() override {
        mFramework.reset(IEBFramework::Create(EBF_MAINLOOP_TIMEOUT_INFINITE,
                                              EBF_NO_WATCHDOG,
                                              EEBFLogSeverityMax));
        ASSERT_NE(nullptr, mFramework.get());

        IEBFrameworkInternal* frameworkInternal =
            dynamic_cast<IEBFrameworkInternal*>(mFramework.get());
        ASSERT_NE(nullptr, frameworkInternal);

        mTimerMgr.reset(IEBFTimerMgr::Create(*frameworkInternal));
        ASSERT_NE(nullptr, mTimerMgr.get());

        mShutdownParticipant =
            dynamic_cast<IEBFShutdownParticipant*>(mTimerMgr.get());
        ASSERT_NE(nullptr, mShutdownParticipant);
    }

    void TearDown() override {
        shutdownTimerMgr();
        mTimerMgr.reset();
        mFramework.reset();
    }

    void shutdownTimerMgr() {
        if (mShutdownParticipant && !mShutdownStarted) {
            EXPECT_EQ(EEBFResOk,
                      mShutdownParticipant->PrepareShutdown(EBF_SF_NONE));
            EXPECT_EQ(EEBFResOk, mShutdownParticipant->StartShutdown());
            mShutdownStarted = true;

            shared_ptr<CEBFShutdownWaitContext> context =
                make_shared<CEBFShutdownWaitContext>();
            EXPECT_EQ(EEBFResOk,
                      mShutdownParticipant->WaitForShutdownComplete(context));
            EXPECT_EQ(EEBFResOk, context->Wait());
            EXPECT_EQ(EEBFResOk, mShutdownParticipant->FinalizeShutdown());
        }
    }

    unique_ptr<IEBFramework> mFramework;
    unique_ptr<IEBFTimerMgr> mTimerMgr;
    IEBFShutdownParticipant* mShutdownParticipant = nullptr;
    bool mShutdownStarted = false;
};

class TimerExpiredConsumer : public IEBFTimerExpiredEventConsumer {
public:
    explicit TimerExpiredConsumer(IEBFramework& aFramework, const string& aName)
        : IEBFTimerExpiredEventConsumer(aName)
        , mFramework(aFramework)
        , mSubscribeResult(EEBFResUnknown)
        , mEventCount(0) {
        mSubscribeResult = mFramework.SubscribeConsumer(this);
    }

    ~TimerExpiredConsumer() override { mFramework.UnsubscribeConsumer(this); }

    void HandleEvent(const CEBFTimerExpiredEvent& aEvent) override {
        ++mEventCount;
        mLastTimerName = aEvent.Name();
        mEndTimes.push_back(aEvent.EndTime());
    }

    EEBFResult SubscribeResult() const { return mSubscribeResult; }
    int EventCount() const { return mEventCount; }
    const string& LastTimerName() const { return mLastTimerName; }
    const system_clock::time_point& EndTime(size_t aIndex) const {
        return mEndTimes.at(aIndex);
    }

private:
    IEBFramework& mFramework;
    EEBFResult mSubscribeResult;
    int mEventCount;
    string mLastTimerName;
    vector<system_clock::time_point> mEndTimes;
};

class TimerStartedConsumer : public IEBFTimerStartedEventConsumer {
public:
    explicit TimerStartedConsumer(IEBFramework& aFramework, const string& aName)
        : IEBFTimerStartedEventConsumer(aName)
        , mFramework(aFramework)
        , mSubscribeResult(mFramework.SubscribeConsumer(this)) {}

    ~TimerStartedConsumer() override { mFramework.UnsubscribeConsumer(this); }

    void HandleEvent(const CEBFTimerStartedEvent& aEvent) override {
        mEndTimes.push_back(aEvent.EndTime());
    }

    EEBFResult SubscribeResult() const { return mSubscribeResult; }
    size_t EventCount() const { return mEndTimes.size(); }
    const system_clock::time_point& EndTime(size_t aIndex) const {
        return mEndTimes.at(aIndex);
    }

private:
    IEBFramework& mFramework;
    EEBFResult mSubscribeResult;
    vector<system_clock::time_point> mEndTimes;
};

TEST_F(CEBFTimerMgrTest, StartRejectsDuplicateNamesAndStopRemovesTimer) {
    EXPECT_EQ(EEBFResOk, mTimerMgr->StartTimer("manager-basic", 60000, 1));
    EXPECT_TRUE(mTimerMgr->IsTimerActive("manager-basic"));

    EXPECT_EQ(EEBFResAlreadyExists,
              mTimerMgr->StartTimer("manager-basic", 60000, 1));
    EXPECT_EQ(EEBFResOk, mTimerMgr->StopTimer("manager-basic"));
    EXPECT_FALSE(mTimerMgr->IsTimerActive("manager-basic"));
    EXPECT_EQ(EEBFResNoEntity, mTimerMgr->StopTimer("manager-basic"));
}

TEST_F(CEBFTimerMgrTest, RestartUpdatesExistingTimerDeadline) {
    TimerExpiredConsumer consumer(*mFramework, "manager-restart");
    ASSERT_EQ(EEBFResOk, consumer.SubscribeResult());

    EXPECT_EQ(EEBFResNoEntity, mTimerMgr->RestartTimer("missing", 100, 1));

    ASSERT_EQ(EEBFResOk, mTimerMgr->StartTimer("manager-restart", 60000, 1));
    EXPECT_TRUE(mTimerMgr->IsTimerActive("manager-restart"));

    // Restart a long timer with a short deadline. Its expiration verifies
    // that the worker observes the updated deadline and is notified to wake.
    EXPECT_EQ(EEBFResOk, mTimerMgr->RestartTimer("manager-restart", 30, 1));
    EXPECT_EQ(EEBFResOk, mFramework->Run(500));

    EXPECT_GE(consumer.EventCount(), 1);
    EXPECT_EQ("manager-restart", consumer.LastTimerName());
    EXPECT_FALSE(mTimerMgr->IsTimerActive("manager-restart"));
}

TEST_F(CEBFTimerMgrTest, ExpiredTimerNotifiesFrameworkEventConsumer) {
    TimerExpiredConsumer consumer(*mFramework, "manager-expiration");
    ASSERT_EQ(EEBFResOk, consumer.SubscribeResult());

    ASSERT_EQ(EEBFResOk, mTimerMgr->StartTimer("manager-expiration", 30, 1));

    // Run() processes the timer-started notification and the later expiration
    // notification while the standalone timer manager works on its own thread.
    EXPECT_EQ(EEBFResOk, mFramework->Run(500));

    EXPECT_EQ(1, consumer.EventCount());
    EXPECT_EQ("manager-expiration", consumer.LastTimerName());
    EXPECT_FALSE(mTimerMgr->IsTimerActive("manager-expiration"));
}

TEST_F(CEBFTimerMgrTest, RepeatingTimerPublishesExpiredAndNextDeadlines) {
    const string timerName = "manager-repeat-deadline";
    TimerStartedConsumer startedConsumer(*mFramework, timerName);
    TimerExpiredConsumer expiredConsumer(*mFramework, timerName);
    ASSERT_EQ(EEBFResOk, startedConsumer.SubscribeResult());
    ASSERT_EQ(EEBFResOk, expiredConsumer.SubscribeResult());

    ASSERT_EQ(EEBFResOk, mTimerMgr->StartTimer(timerName.c_str(), 40, 2));
    ASSERT_EQ(EEBFResOk, mFramework->Run(500));

    ASSERT_EQ(2u, startedConsumer.EventCount());
    ASSERT_EQ(2, expiredConsumer.EventCount());

    const auto& initialDeadline = startedConsumer.EndTime(0);
    const auto& firstExpiredDeadline = expiredConsumer.EndTime(0);
    const auto& nextDeadline = startedConsumer.EndTime(1);
    const auto& secondExpiredDeadline = expiredConsumer.EndTime(1);

    /* The first expiration must report the original deadline, while the
     * second start event must report the next deadline scheduled by Complete.
     * The second expiration must then report that next deadline. */
    const auto deadlineDifference = duration_cast<milliseconds>(
        firstExpiredDeadline > initialDeadline
            ? firstExpiredDeadline - initialDeadline
            : initialDeadline - firstExpiredDeadline);
    EXPECT_LE(deadlineDifference, milliseconds(100));
    EXPECT_GT(nextDeadline, firstExpiredDeadline);

    const auto nextDeadlineDifference =
        duration_cast<milliseconds>(secondExpiredDeadline > nextDeadline
                                        ? secondExpiredDeadline - nextDeadline
                                        : nextDeadline - secondExpiredDeadline);
    EXPECT_LE(nextDeadlineDifference, milliseconds(100));
}

TEST_F(CEBFTimerMgrTest, PrepareShutdownRejectsNewAndRestartedTimers) {
    ASSERT_EQ(EEBFResOk, mTimerMgr->StartTimer("before-shutdown", 60000, 1));

    EXPECT_EQ(EEBFResOk, mShutdownParticipant->PrepareShutdown(EBF_SF_NONE));
    EXPECT_EQ(EEBFResInvalidState,
              mTimerMgr->StartTimer("after-prepare", 100, 1));
    EXPECT_EQ(EEBFResInvalidState,
              mTimerMgr->RestartTimer("before-shutdown", 100, 1));

    shutdownTimerMgr();

    EXPECT_FALSE(mTimerMgr->IsTimerActive("before-shutdown"));
    EXPECT_EQ(EEBFResInvalidState,
              mTimerMgr->StartTimer("after-shutdown", 100, 1));
}

}  // namespace
