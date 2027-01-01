#include <chrono>
#include <iostream>
#include <memory>
#include <thread>

#include "IEBFAsyncTask.hpp"
#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"
#include "TEBFAsyncTaskEvent.hpp"
#include "TEBFEvent.hpp"

using namespace ebf;
using namespace std;
using namespace chrono;

const char* const TASK_NAME = "watchdog-example-task";

EBF_DECLARE_EVENT(CApplicationNormalEvent, IApplicationNormalEventConsumer)

// This task deliberately exceeds its explicitly configured watchdog timeout.
class CWatchdogExampleTask : public IEBFAsyncTask {
public:
    CWatchdogExampleTask()
        : IEBFAsyncTask(TASK_NAME, EEBFTaskPriNormal, 500) {}

    EEBFResult Exec(IEBFramework& aEBF) override {
        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME,
                    "Task started; it will exceed the 500 ms watchdog timeout");
        this_thread::sleep_for(seconds(5));
        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME,
                    "This message is not expected: watchdog should stop the task");
        return EEBFResOk;
    }

    shared_ptr<IEBFAsyncTask> Clone() const override {
        return make_shared<CWatchdogExampleTask>(*this);
    }
};

class CWatchdogTaskCompletedConsumer
    : public IEBFAsyncTaskCompletedEventConsumer {
public:
    explicit CWatchdogTaskCompletedConsumer(IEBFramework& aEBF)
        : IEBFAsyncTaskCompletedEventConsumer(TASK_NAME), mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }

    ~CWatchdogTaskCompletedConsumer() override {
        mEBF.UnsubscribeConsumer(this);
    }

    void HandleEvent(const CEBFAsyncTaskCompletedEvent& aEvent) override {
        LOG_INFO(mEBF, EXM_PROJECT_NAME,
                 "Task completion notification: %s",
                 StrEEBFResult(aEvent.Result()));
    }

private:
    IEBFramework& mEBF;
};

class CApplicationNormalEventConsumer : public IApplicationNormalEventConsumer {
public:
    explicit CApplicationNormalEventConsumer(IEBFramework& aEBF)
        : mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }

    ~CApplicationNormalEventConsumer() override {
        mEBF.UnsubscribeConsumer(this);
    }

    void HandleEvent(const CApplicationNormalEvent&) override {
        LOG_INFO_NA(mEBF, EXM_PROJECT_NAME,
                    "Normal event processed after the watchdog stopped the task");
    }

private:
    IEBFramework& mEBF;
};

int main() {
    int exitCode = 1;
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cerr << "Cannot create EBF!" << endl;
    } else {
        ebf->Logger().AddLogChannel(EEBFLogChannelConsole);

        {
            CWatchdogTaskCompletedConsumer completedConsumer(*ebf);
            CApplicationNormalEventConsumer normalConsumer(*ebf);

            // Run() processes completion and application events on its own thread.
            thread runThread([&ebf]() { ebf->Run(); });

            const EEBFResult submitResult =
                ebf->ExecAsyncTask(CWatchdogExampleTask());
            const bool accepted =
                submitResult == EEBFResOk || submitResult == EEBFResPending;
            LOG_INFO(*ebf, EXM_PROJECT_NAME, "Task submission: %s",
                     StrEEBFResult(submitResult));

            /*
             * The task timeout is 500 ms. This demonstration wait leaves
             * enough time for the watchdog to stop its worker and for Run()
             * to deliver the completion notification.
             *
             * Forced termination is not normal C++ stack unwinding on Windows:
             * destructors may not run. Therefore Exec() above deliberately
             * owns no mutexes, handles, heap resources, or other objects that
             * require cleanup, and receives no such resources from the caller.
             */
            this_thread::sleep_for(milliseconds(1500));

            // EBF remains usable after the timed-out worker has been stopped.
            ebf->SendEvent(CApplicationNormalEvent());
            this_thread::sleep_for(milliseconds(100));

            ebf->Exit();
            runThread.join();
            exitCode = accepted ? 0 : 1;
        }

        ebf->Shutdown();
    }

    return exitCode;
}
