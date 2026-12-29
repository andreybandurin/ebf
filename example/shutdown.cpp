/******************************************************************************
 * shutdown.cpp - Coordinated shutdown usage examples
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
 ******************************************************************************/

#include <condition_variable>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "IEBFAsyncTask.hpp"
#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"
#include "TEBFEvent.hpp"

using namespace ebf;
using namespace std;

/*
 * This example demonstrates the supported places from which the public
 * IEBFramework::Shutdown() method can be called.
 *
 * Run one scenario:
 *   shutdown consumer
 *   shutdown run
 *   shutdown async
 *   shutdown main
 *   shutdown direct
 *
 * Without an argument, all scenarios are executed sequentially. Every
 * scenario creates a separate framework instance.
 *
 * EBF_SF_NONE requests a graceful shutdown: pending events and tasks are not
 * cancelled, and running work is allowed to complete.
 */

EBF_DECLARE_EVENT(CShutdownRequestEvent, IShutdownRequestConsumer)
EBF_DECLARE_EVENT(CRunReadyEvent, IRunReadyEventConsumer)

// Signals main() when Run() has entered event processing. This avoids racing
// the main-thread Exit()/Shutdown() scenario against the Run() thread startup.
class CRunReadyConsumer : public IRunReadyEventConsumer {
public:
    CRunReadyConsumer(IEBFramework& aEBF, mutex& aMtx, condition_variable& aCnd,
                      bool& aReady)
        : mEBF(aEBF), mMtx(aMtx), mCnd(aCnd), mReady(aReady) {
        mEBF.SubscribeConsumer(this);
    }

    ~CRunReadyConsumer() override { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CRunReadyEvent&) override {
        lock_guard<mutex> lock(mMtx);
        (void)lock;

        mReady = true;
        mCnd.notify_one();
    }

private:
    IEBFramework& mEBF;
    mutex& mMtx;
    condition_variable& mCnd;
    bool& mReady;
};

// A consumer used by the first two scenarios. Exit() is always requested from
// the event-processing thread. In the first scenario Shutdown() is requested
// from the same callback; in the second it is requested by the Run() thread
// after Run() has returned.
class CShutdownConsumer : public IShutdownRequestConsumer {
public:
    CShutdownConsumer(IEBFramework& aEBF, bool aShutdownFromCallback,
                      const shared_ptr<EEBFResult>& aShutdownResult)
        : mEBF(aEBF)
        , mShutdownFromCallback(aShutdownFromCallback)
        , mShutdownResult(aShutdownResult) {
        mEBF.SubscribeConsumer(this);
    }

    ~CShutdownConsumer() override { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CShutdownRequestEvent&) override {
        LOG_INFO_NA(mEBF, EXM_PROJECT_NAME,
                    "Consumer: request Exit() from the Run() thread");

        const EEBFResult exitResult = mEBF.Exit();
        LOG_INFO(mEBF, EXM_PROJECT_NAME,
                 "Consumer: Exit() returned %s, (expected: EEBFResOk)",
                 StrEEBFResult[static_cast<int>(exitResult)]);

        if (mShutdownFromCallback) {
            LOG_INFO_NA(mEBF, EXM_PROJECT_NAME,
                        "Consumer: request Shutdown() from the callback");
            *mShutdownResult = mEBF.Shutdown(EBF_SF_NONE);
            LOG_INFO(mEBF, EXM_PROJECT_NAME,
                     "Consumer: Shutdown() returned %s (Pending is expected)",
                     StrEEBFResult[static_cast<int>(*mShutdownResult)]);
        }
    }

private:
    IEBFramework& mEBF;
    const bool mShutdownFromCallback;
    shared_ptr<EEBFResult> mShutdownResult;
};

// This task requests both Exit() and Shutdown() from its AsyncTask worker.
// The task instance is cloned by EBF, so the result holder is shared with main.
class CShutdownAsyncTask : public IEBFAsyncTask {
public:
    explicit CShutdownAsyncTask(const shared_ptr<EEBFResult>& aShutdownResult)
        : IEBFAsyncTask("shutdown-example-task", EEBFTaskPriNormal,
                        EBF_NO_WATCHDOG)
        , mShutdownResult(aShutdownResult) {}

    EEBFResult Exec(IEBFramework& aEBF) override {
        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME,
                    "AsyncTask: request Exit() from the worker thread");

        const EEBFResult exitResult = aEBF.Exit();
        LOG_INFO(aEBF, EXM_PROJECT_NAME,
                 "AsyncTask: Exit() returned %s, (expected: EEBFResOk)",
                 StrEEBFResult[static_cast<int>(exitResult)]);

        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME,
                    "AsyncTask: request Shutdown() from the worker thread");
        *mShutdownResult = aEBF.Shutdown(EBF_SF_NONE);
        LOG_INFO(aEBF, EXM_PROJECT_NAME,
                 "AsyncTask: Shutdown() returned %s (Pending is expected)",
                 StrEEBFResult[static_cast<int>(*mShutdownResult)]);

        return EEBFResOk;
    }

    shared_ptr<IEBFAsyncTask> Clone() const override {
        return make_shared<CShutdownAsyncTask>(*this);
    }

private:
    shared_ptr<EEBFResult> mShutdownResult;
};

/*
 * Scenario 1:
 *   - Run() executes on its own thread.
 *   - The consumer calls Exit(), then Shutdown().
 *   - Shutdown() must return Pending because the caller is the Run() thread.
 *   - main() calls Shutdown() after Run() has returned to wait for completion.
 */
static void runConsumerScenario() {
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cerr << "Cannot create EBF for consumer scenario" << endl;
    } else {
        ebf->Logger().AddLogChannel(EEBFLogChannelConsole);
        shared_ptr<EEBFResult> consumerShutdownResult =
            make_shared<EEBFResult>(EEBFResUnknown);
        CShutdownConsumer consumer(*ebf, true, consumerShutdownResult);
        (void)consumer;

        thread runThread([&ebf]() {
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Run thread: entering Run()");
            const EEBFResult runResult = ebf->Run();
            LOG_INFO(*ebf, EXM_PROJECT_NAME,
                     "Run thread: Run() returned %s, (expected: EEBFResOk)",
                     StrEEBFResult[static_cast<int>(runResult)]);
        });

        ebf->SendEvent(CShutdownRequestEvent());
        runThread.join();

        LOG_INFO(*ebf, EXM_PROJECT_NAME,
                 "Consumer: its Shutdown() call returned %s, (expected: "
                 "EEBFResPending)",
                 StrEEBFResult[static_cast<int>(*consumerShutdownResult)]);

        // The callback's call is asynchronous (Pending). Wait from main so
        // this example also demonstrates how an external caller observes the
        // final coordinator result before the framework is destroyed.
        const EEBFResult shutdownResult = ebf->Shutdown(EBF_SF_NONE);
        LOG_INFO(*ebf, EXM_PROJECT_NAME,
                 "main: final Shutdown() returned %s (expected: "
                 "EEBFResOk)",
                 StrEEBFResult[static_cast<int>(shutdownResult)]);
    }
}

/*
 * Scenario 2:
 *   - The consumer requests Exit().
 *   - Run() leaves its event loop and returns.
 *   - Run() returns without initiating coordinated shutdown.
 *   - The same OS thread then calls Shutdown() as an external caller; it waits
 *     for completion because Run()'s thread registration has been released.
 */
static void runThreadScenario() {
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cerr << "Cannot create EBF for Run-thread scenario" << endl;
    } else {
        ebf->Logger().AddLogChannel(EEBFLogChannelConsole);
        shared_ptr<EEBFResult> consumerShutdownResult =
            make_shared<EEBFResult>(EEBFResUnknown);
        CShutdownConsumer consumer(*ebf, false, consumerShutdownResult);
        (void)consumer;

        thread runThread([&ebf]() {
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Run thread: entering Run()");
            const EEBFResult runResult = ebf->Run();
            LOG_INFO(
                *ebf, EXM_PROJECT_NAME,
                "Run thread: Run() returned %s, (expected: EEBFResOk)",
                StrEEBFResult[static_cast<int>(runResult)]);

            /*
             * Run() has returned, so its scoped thread registration has
             * already been removed. Shutdown() now waits like an external
             * caller, even though it is executed by the same std::thread.
             */
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                        "Run thread: call Shutdown() after Run()");
            const EEBFResult shutdownResult = ebf->Shutdown(EBF_SF_NONE);
            LOG_INFO(
                *ebf, EXM_PROJECT_NAME,
                "Run thread: Shutdown() returned %s, (expected: EEBFResOk)",
                StrEEBFResult[static_cast<int>(shutdownResult)]);
        });

        ebf->SendEvent(CShutdownRequestEvent());
        runThread.join();
    }
}

/* Scenario 3: an AsyncTask worker calls Exit(), then Shutdown(). */
static void runAsyncTaskScenario() {
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cerr << "Cannot create EBF for AsyncTask scenario" << endl;
    } else {
        ebf->Logger().AddLogChannel(EEBFLogChannelConsole);
        shared_ptr<EEBFResult> taskShutdownResult =
            make_shared<EEBFResult>(EEBFResUnknown);

        thread runThread([&ebf]() {
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Run thread: entering Run()");
            const EEBFResult runResult = ebf->Run();
            LOG_INFO(*ebf, EXM_PROJECT_NAME,
                     "Run thread: Run() returned %s, (expected: EEBFResOk)",
                     StrEEBFResult[static_cast<int>(runResult)]);
        });

        CShutdownAsyncTask task(taskShutdownResult);
        const EEBFResult taskResult = ebf->ExecAsyncTask(task);
        LOG_INFO(*ebf, EXM_PROJECT_NAME,
                 "ExecAsyncTask() returned %s, (expected: EEBFResOk)",
                 StrEEBFResult[static_cast<int>(taskResult)]);

        runThread.join();

        /*
         * The task worker is a shutdown participant. This external call waits
         * until the worker has left Exec() and the coordinator has completed.
         */
        const EEBFResult shutdownResult = ebf->Shutdown(EBF_SF_NONE);
        LOG_INFO(*ebf, EXM_PROJECT_NAME,
                 "main: Shutdown() after AsyncTask returned %s, (expected: "
                 "EEBFResOk)",
                 StrEEBFResult[static_cast<int>(shutdownResult)]);
        LOG_INFO(*ebf, EXM_PROJECT_NAME,
                 "AsyncTask: its Shutdown() call returned %s, (expected: "
                 "EEBFResPending)",
                 StrEEBFResult[static_cast<int>(*taskShutdownResult)]);
    }
}

/* Scenario 4: main() requests Exit(), then synchronously waits in Shutdown().
 */
static void runMainScenario() {
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cerr << "Cannot create EBF for main-thread scenario" << endl;
    } else {
        ebf->Logger().AddLogChannel(EEBFLogChannelConsole);

        mutex readyMtx;
        condition_variable readyCnd;
        bool runReady = false;
        CRunReadyConsumer readyConsumer(*ebf, readyMtx, readyCnd, runReady);

        thread runThread([&ebf]() {
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Run thread: entering Run()");
            const EEBFResult runResult = ebf->Run();
            LOG_INFO(*ebf, EXM_PROJECT_NAME,
                     "Run thread: Run() returned %s, (expected: EEBFResOk)",
                     StrEEBFResult[static_cast<int>(runResult)]);
        });

        // Wait until Run() has actually dispatched an event before requesting
        // Exit(), so the scenario does not depend on thread scheduling.
        ebf->SendEvent(CRunReadyEvent());
        {
            unique_lock<mutex> lock(readyMtx);
            readyCnd.wait(lock, [&runReady]() { return runReady; });
        }

        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "main: request Exit()");
        const EEBFResult exitResult = ebf->Exit();
        LOG_INFO(*ebf, EXM_PROJECT_NAME,
                 "main: Exit() returned %s, (expected: EEBFResOk)",
                 StrEEBFResult[static_cast<int>(exitResult)]);

        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                    "main: request Shutdown() and wait for completion");
        const EEBFResult shutdownResult = ebf->Shutdown(EBF_SF_NONE);
        LOG_INFO(*ebf, EXM_PROJECT_NAME,
                 "main: Shutdown() returned %s, (expected: EEBFResOk)",
                 StrEEBFResult[static_cast<int>(shutdownResult)]);

        runThread.join();
    }
}

/* Scenario 5: Shutdown() is called immediately, without Run() or Exit(). */
static void runDirectShutdownScenario() {
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cerr << "Cannot create EBF for direct-shutdown scenario" << endl;
    } else {
        ebf->Logger().AddLogChannel(EEBFLogChannelConsole);

        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                    "main: call Shutdown() immediately after Create()");
        const EEBFResult shutdownResult = ebf->Shutdown(EBF_SF_NONE);
        LOG_INFO(*ebf, EXM_PROJECT_NAME,
                 "main: Shutdown() returned %s, (expected: EEBFResOk)",
                 StrEEBFResult[static_cast<int>(shutdownResult)]);
    }
}

int main(int argc, char* argv[]) {
    const string scenario = (argc > 1) ? argv[1] : "all";

    if (scenario == "all" || scenario == "consumer") {
        runConsumerScenario();
    }
    if (scenario == "all" || scenario == "run") {
        runThreadScenario();
    }
    if (scenario == "all" || scenario == "async") {
        runAsyncTaskScenario();
    }
    if (scenario == "all" || scenario == "main") {
        runMainScenario();
    }
    if (scenario == "all" || scenario == "direct") {
        runDirectShutdownScenario();
    }

    int ret = 0;
    if (scenario != "all" && scenario != "consumer" && scenario != "run" &&
        scenario != "async" && scenario != "main" && scenario != "direct") {
        cerr << "Unknown scenario: " << scenario << endl;
        cerr << "Usage: shutdown [all|consumer|run|async|main|direct]" << endl;
        ret = 1;
    }

    return ret;
}
