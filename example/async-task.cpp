#include <chrono>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>
#include <thread>

#include "IEBFAsyncTask.hpp"
#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"
#include "TEBFAsyncTaskEvent.hpp"

using namespace ebf;
using namespace std;
using namespace chrono;

const char* const TASK_NAME = "async-task-example";

struct AsyncTaskResultData {
    string mMessage;
    uint32_t mProcessedItems;
};

// The data-event macro builds both the completion event and its typed consumer.
// The task name is used as a filter, so only this task's completion is handled.
EBF_DECLARE_ASYNC_TASK_DATA_EVENT(CApplicationAsyncTaskCompletedEvent,
                                  IApplicationAsyncTaskCompletedConsumer,
                                  AsyncTaskResultData)

// EBF executes a copy of the task object on one of its worker threads.
class CApplicationAsyncTask : public IEBFAsyncTask {
public:
    CApplicationAsyncTask()
        : IEBFAsyncTask(TASK_NAME, EEBFTaskPriNormal, EBF_NO_WATCHDOG) {}

    // Exec() runs independently from the framework's event-processing thread.
    // Blocking work belongs here; completion callbacks should remain short.
    EEBFResult Exec(IEBFramework& aEBF) override {
        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME,
                    "Background task: processing application data...");
        this_thread::sleep_for(milliseconds(1000));
        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME, "Background task: processing done");
        return EEBFResOk;
    }

    // EBF stores and executes its own copy of the task object.
    shared_ptr<IEBFAsyncTask> Clone() const override {
        return make_shared<CApplicationAsyncTask>(*this);
    }

    // GetResult() is called after Exec(). Return a typed event to deliver
    // application-specific result data through the regular EBF event queue.
    shared_ptr<IEBFAsyncTaskEvent> GetResult(
        EEBFResult aResult) const override {
        AsyncTaskResultData data = {
            "Application data processed by the asynchronous task", 25u};
        return make_shared<CApplicationAsyncTaskCompletedEvent>(Name(), aResult,
                                                                data);
    }
};

class CApplicationAsyncTaskCompletedConsumer
    : public IApplicationAsyncTaskCompletedConsumer {
public:
    explicit CApplicationAsyncTaskCompletedConsumer(IEBFramework& aEBF)
        : IApplicationAsyncTaskCompletedConsumer(TASK_NAME), mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }

    ~CApplicationAsyncTaskCompletedConsumer() override {
        mEBF.UnsubscribeConsumer(this);
    }

    // This callback runs on the Run() thread, not on the task worker thread.
    void HandleEvent(
        const CApplicationAsyncTaskCompletedEvent& aEvent) override {
        LOG_INFO(mEBF, EXM_PROJECT_NAME,
                 "Task completed: result=%s, processed=%u items, message='%s'",
                 StrEEBFResult(aEvent.Result()), aEvent.Data().mProcessedItems,
                 aEvent.Data().mMessage.c_str());
    }

private:
    IEBFramework& mEBF;
};

int main() {
    int exitCode = 1;

    // Create EBF. Its event loop and asynchronous worker pool are managed
    // independently, but completion notifications are delivered by Run().
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cerr << "Cannot create EBF!" << endl;
    } else {
        ebf->Logger().AddLogChannel(EEBFLogChannelConsole);

        {
            // Subscribe before submitting the task so its completion cannot
            // arrive before the consumer is registered.
            CApplicationAsyncTaskCompletedConsumer consumer(*ebf);

            // Run() blocks while processing events, so keep it on its own
            // thread. ExecAsyncTask() then schedules work on an EBF worker.
            thread runThread([&ebf]() { ebf->Run(); });

            const EEBFResult submitResult =
                ebf->ExecAsyncTask(CApplicationAsyncTask());
            const bool accepted =
                submitResult == EEBFResOk || submitResult == EEBFResPending;

            LOG_INFO(*ebf, EXM_PROJECT_NAME, "Task submission: %s",
                     StrEEBFResult(submitResult));

            // Demonstration wait only: Exec() takes about one second, and the
            // extra margin lets Run() deliver the completion event before
            // Exit().
            this_thread::sleep_for(milliseconds(1500));

            // Exit() drains events queued before its internal exit request.
            ebf->Exit();
            runThread.join();
            exitCode = accepted ? 0 : 1;
        }

        // Keep consumers alive until Run() has stopped, then shut EBF down
        // explicitly before releasing the framework instance.
        ebf->Shutdown();
    }

    return exitCode;
}
