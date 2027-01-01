/*
 * watchdog-ut.cpp - Unit tests for CEBFWatchdog and CEBFWatcher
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

#include "CEBFShutdownWaitContext.hpp"
#include "CEBFWatchdog.hpp"
#include "IEBFShutdownParticipant.hpp"
#include "IEBFWatchdog.hpp"
#include "IEBFramework.hpp"
#include "IEBFrameworkInternal.hpp"
#include "TEBFTimerEvent.hpp"

namespace {

using namespace std;
using namespace std::chrono;
using namespace ebf;

/*
 * The watchdog is created independently from CEBFramework. The framework
 * provides event subscription and thread services used by CEBFWatcher.
 * The fixture always releases its active watcher before waiting for shutdown.
 */
class CEBFWatchdogTest : public ::testing::Test {
protected:
    void SetUp() override {
        mFramework.reset(IEBFramework::Create(EBF_MAINLOOP_TIMEOUT_INFINITE,
                                              EBF_NO_WATCHDOG,
                                              EEBFLogSeverityMax));
        ASSERT_NE(nullptr, mFramework.get());

        mFrameworkInternal =
            dynamic_cast<IEBFrameworkInternal*>(mFramework.get());
        ASSERT_NE(nullptr, mFrameworkInternal);

        mWatchdog.reset(IEBFWatchdog::Create(*mFrameworkInternal));
        ASSERT_NE(nullptr, mWatchdog.get());

        mShutdownParticipant =
            dynamic_cast<IEBFShutdownParticipant*>(mWatchdog.get());
        ASSERT_NE(nullptr, mShutdownParticipant);
    }

    void TearDown() override {
        releaseActiveWatcher();
        shutdownWatchdog();
        mWatchdog.reset();
        mFramework.reset();
    }

    EEBFResult watch(const string& aName, uint32_t aTimeoutMs) {
        const EEBFResult result = mWatchdog->Watch(aName, aTimeoutMs);
        if (result == EEBFResOk && aTimeoutMs != EBF_NO_WATCHDOG) {
            mActiveWatcherName = aName;
        }
        return result;
    }

    EEBFResult coolDown(const string& aName) {
        const EEBFResult result = mWatchdog->CoolDown(aName);
        if (result == EEBFResOk) {
            mActiveWatcherName.clear();
        }
        return result;
    }

    void releaseActiveWatcher() {
        if (!mActiveWatcherName.empty() && mWatchdog) {
            mWatchdog->CoolDown(mActiveWatcherName);
            mActiveWatcherName.clear();
        }
    }

    void shutdownWatchdog() {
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
    unique_ptr<IEBFWatchdog> mWatchdog;
    IEBFShutdownParticipant* mShutdownParticipant = nullptr;
    string mActiveWatcherName;
    bool mShutdownPrepared = false;
    bool mShutdownFinalized = false;
};

TEST_F(CEBFWatchdogTest, DisabledTimeoutDoesNotCreateWatcher) {
    EXPECT_EQ(EEBFResOk, watch("watchdog-disabled", EBF_NO_WATCHDOG));
    EXPECT_EQ(EEBFResNoEntity,
              mWatchdog->CoolDown(string("watchdog-disabled")));
}

TEST_F(CEBFWatchdogTest, RejectsDuplicateActiveNameAndAllowsReactivation) {
    ASSERT_EQ(EEBFResOk, watch("watchdog-duplicate", 60000));
    EXPECT_TRUE(mFramework->IsTimerActive("_EBF:WD watchdog-duplicate"));
    EXPECT_EQ(EEBFResAlreadyExists,
              mWatchdog->Watch("watchdog-duplicate", 60000));

    ASSERT_EQ(EEBFResOk, coolDown("watchdog-duplicate"));
    EXPECT_FALSE(mFramework->IsTimerActive("_EBF:WD watchdog-duplicate"));

    // An inactive watcher with the same name is reused rather than duplicated.
    EXPECT_EQ(EEBFResOk, watch("watchdog-duplicate", 60000));
    EXPECT_TRUE(mFramework->IsTimerActive("_EBF:WD watchdog-duplicate"));
    ASSERT_EQ(EEBFResOk, mWatchdog->CoolDown(NativeThreadHandle()));
    EXPECT_FALSE(mFramework->IsTimerActive("_EBF:WD watchdog-duplicate"));
    mActiveWatcherName.clear();
}

TEST_F(CEBFWatchdogTest, CoolDownUnknownNameReturnsNoEntity) {
    EXPECT_EQ(EEBFResNoEntity, mWatchdog->CoolDown(string("watchdog-missing")));
}

TEST_F(CEBFWatchdogTest, PrepareShutdownRejectsNewWatchers) {
    ASSERT_EQ(EEBFResOk, mShutdownParticipant->PrepareShutdown(EBF_SF_NONE));
    mShutdownPrepared = true;

    EXPECT_EQ(EEBFResInvalidState,
              mWatchdog->Watch("watchdog-after-prepare", 60000));

    shutdownWatchdog();
}

TEST_F(CEBFWatchdogTest, ShutdownWaitsUntilActiveWatcherIsReleased) {
    ASSERT_EQ(EEBFResOk, watch("watchdog-shutdown-active", 60000));
    ASSERT_EQ(EEBFResOk, mShutdownParticipant->PrepareShutdown(EBF_SF_NONE));
    mShutdownPrepared = true;
    ASSERT_EQ(EEBFResOk, mShutdownParticipant->StartShutdown());

    shared_ptr<CEBFShutdownWaitContext> context =
        make_shared<CEBFShutdownWaitContext>();
    ASSERT_EQ(EEBFResOk,
              mShutdownParticipant->WaitForShutdownComplete(context));

    // A shutdown request disables timeout termination but still waits for
    // owners to release their active watcher registrations.
    ASSERT_EQ(EEBFResOk, coolDown("watchdog-shutdown-active"));
    EXPECT_EQ(EEBFResOk, context->Wait());
    EXPECT_EQ(EEBFResOk, mShutdownParticipant->FinalizeShutdown());
    mShutdownFinalized = true;
}

TEST_F(CEBFWatchdogTest, PendingExpirationDoesNotTerminateThreadAfterPrepare) {
    ASSERT_EQ(EEBFResOk, watch("watchdog-expiration-after-prepare", 60000));
    ASSERT_EQ(EEBFResOk, mShutdownParticipant->PrepareShutdown(EBF_SF_NONE));
    mShutdownPrepared = true;

    // The expiration is queued after preparation. It must be discarded by
    // the watchdog worker rather than terminating the watched test thread.
    mWatchdog->NotifyWatchdogTimerExpired("_EBF:WD watchdog-expiration-after-prepare");

    ASSERT_EQ(EEBFResOk, mShutdownParticipant->StartShutdown());

    shared_ptr<CEBFShutdownWaitContext> context =
        make_shared<CEBFShutdownWaitContext>();
    ASSERT_EQ(EEBFResOk,
              mShutdownParticipant->WaitForShutdownComplete(context));

    ASSERT_EQ(EEBFResOk, coolDown("watchdog-expiration-after-prepare"));
    EXPECT_EQ(EEBFResOk, context->Wait());
    EXPECT_EQ(EEBFResOk, mShutdownParticipant->FinalizeShutdown());
    mShutdownFinalized = true;
}

TEST_F(CEBFWatchdogTest, ShutdownCompletesImmediatelyWithoutActiveWatchers) {
    ASSERT_EQ(EEBFResInvalidArgument,
              mShutdownParticipant->WaitForShutdownComplete(nullptr));

    ASSERT_EQ(EEBFResOk, mShutdownParticipant->PrepareShutdown(EBF_SF_NONE));
    mShutdownPrepared = true;
    ASSERT_EQ(EEBFResOk, mShutdownParticipant->StartShutdown());

    shared_ptr<CEBFShutdownWaitContext> context =
        make_shared<CEBFShutdownWaitContext>();
    ASSERT_EQ(EEBFResOk,
              mShutdownParticipant->WaitForShutdownComplete(context));
    EXPECT_EQ(EEBFResOk, context->Wait());
    EXPECT_EQ(EEBFResOk, mShutdownParticipant->FinalizeShutdown());
    mShutdownFinalized = true;
}

/*
 * CEBFWatcher is also exercised directly so its per-thread registration and
 * timer-event filtering can be checked independently from the watchdog list.
 * Tests never invoke AbortWatchedThread(): that operation intentionally
 * terminates the watched thread.
 */
class CEBFWatcherTest : public ::testing::Test {
protected:
    void SetUp() override {
        mFramework.reset(IEBFramework::Create(EBF_MAINLOOP_TIMEOUT_INFINITE,
                                              EBF_NO_WATCHDOG,
                                              EEBFLogSeverityMax));
        ASSERT_NE(nullptr, mFramework.get());

        mFrameworkInternal =
            dynamic_cast<IEBFrameworkInternal*>(mFramework.get());
        ASSERT_NE(nullptr, mFrameworkInternal);
    }

    unique_ptr<IEBFramework> mFramework;
    IEBFrameworkInternal* mFrameworkInternal = nullptr;
};

TEST_F(CEBFWatcherTest,
       WatchMeRejectsDuplicateActivationAndCoolDownReleasesIt) {
    CEBFWatcher watcher(*mFrameworkInternal, "watcher-direct", 1000);

    EXPECT_EQ("watcher-direct", watcher.Name());
    EXPECT_EQ("_EBF:WD watcher-direct", watcher.TimerName());
    EXPECT_FALSE(watcher.IsWatched());

    ASSERT_EQ(EEBFResOk, watcher.WatchMe());
    EXPECT_TRUE(watcher.IsWatched());
    EXPECT_TRUE(watcher.IsCurrentThread());
    EXPECT_TRUE(mFramework->IsTimerActive(watcher.TimerName().c_str()));
    EXPECT_EQ(EEBFResAlreadyExists, watcher.WatchMe());

    watcher.CoolDown();
    EXPECT_FALSE(watcher.IsWatched());
    EXPECT_FALSE(watcher.IsCurrentThread());
    EXPECT_FALSE(mFramework->IsTimerActive(watcher.TimerName().c_str()));

    // CoolDown on an inactive watcher is harmless.
    watcher.CoolDown();
    EXPECT_FALSE(watcher.IsWatched());
}

TEST_F(CEBFWatcherTest, UnwatchReleasesRegistrationWithoutTerminatingThread) {
    CEBFWatcher watcher(*mFrameworkInternal, "watcher-unwatch", 1000);

    ASSERT_EQ(EEBFResOk, watcher.WatchMe());
    watcher.Unwatch();

    EXPECT_FALSE(watcher.IsWatched());
    EXPECT_FALSE(watcher.IsCurrentThread());
}

TEST_F(CEBFWatcherTest, IgnoresTimerExpirationForAnotherWatcher) {
    CEBFWatcher watcher(*mFrameworkInternal, "watcher-filter", 1000);

    ASSERT_EQ(EEBFResOk, watcher.WatchMe());

    CEBFTimerExpiredEvent unrelatedEvent("another-watcher",
                                         system_clock::now());
    watcher.HandleEvent(unrelatedEvent);

    EXPECT_TRUE(watcher.IsWatched());
    watcher.CoolDown();
    EXPECT_FALSE(watcher.IsWatched());
}

}  // namespace
