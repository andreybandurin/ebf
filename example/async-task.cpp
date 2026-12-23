#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <list>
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

/*
 * This example demonstrates two ways to receive the result of an asynchronous
 * task:
 *
 * 1. CBasicAsyncTask uses the default GetResult() implementation. EBF creates
 *    a regular CEBFAsyncTaskCompletedEvent containing the task name and status.
 * 2. CDataAsyncTask overrides GetResult() and creates a derived completion
 *    event with additional application-specific data.
 *
 * A task's Exec() method is executed by an EBF worker thread, independently
 * of the framework's event-processing thread. Blocking operations are
 * therefore allowed inside Exec(); this example uses sleep_for() to simulate
 * work that takes some time. Completion callbacks, in contrast, run on the
 * event-processing thread and should return quickly.
 *
 * Task names are used to identify tasks and to route completion events to
 * consumers. Names beginning with "_EBF" are reserved for internal EBF use.
 */

const char* const BASIC_TASK_NAME = "async-task-basic";
const char* const DATA_TASK_NAME = "async-task-with-result-data";

// A minimal asynchronous task. The task name and priority are passed to the
// IEBFAsyncTask base class. EBF_NO_WATCHDOG disables the task watchdog for this
// example so that the deliberate sleep is not treated as a timeout.
class CBasicAsyncTask : public IEBFAsyncTask {
public:
    CBasicAsyncTask()
        : IEBFAsyncTask(BASIC_TASK_NAME, EEBFTaskPriNormal, EBF_NO_WATCHDOG) {}

    // Exec() contains the actual task work and runs on a worker thread.
    // Return an EEBFResult status when the work is finished.
    EEBFResult Exec(IEBFramework& aEBF) override {
        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME,
                    "Basic task: sleeping for 1200 ms...");
        this_thread::sleep_for(milliseconds(1200));
        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME, "Basic task: work completed");
        return EEBFResOk;
    }

    // EBF stores its own task instance. Clone() therefore returns a copy of
    // this task object.
    shared_ptr<IEBFAsyncTask> Clone() const override {
        return make_shared<CBasicAsyncTask>(*this);
    }
};

// Custom completion event extending the standard task-completed event.
// The base class already carries the task name and execution status; this
// derived class adds an arbitrary string and uint32_t payload.
class CDataCompletedEvent : public CEBFAsyncTaskCompletedEvent {
public:
    CDataCompletedEvent(const string& aName, EEBFResult aResult,
                        const string& aMessage, uint32_t aValue)
        : CEBFAsyncTaskCompletedEvent(aName, aResult)
        , mMessage(aMessage)
        , mValue(aValue) {}

    const string& Message() const { return mMessage; }
    uint32_t Value() const { return mValue; }

    // Events are copied by the framework while being queued/dispatched, so
    // the derived event must clone itself without slicing off its payload.
    shared_ptr<IEBFEvent> Clone() const override {
        return make_shared<CDataCompletedEvent>(*this);
    }

private:
    string mMessage;
    uint32_t mValue;
};

// This task demonstrates how to attach application data to a completion
// notification by overriding GetResult().
class CDataAsyncTask : public IEBFAsyncTask {
public:
    CDataAsyncTask()
        : IEBFAsyncTask(DATA_TASK_NAME, EEBFTaskPriNormal, EBF_NO_WATCHDOG) {}

    // This work is independent of the framework event loop and runs on a
    // worker thread, just like Exec() in the basic task above.
    EEBFResult Exec(IEBFramework& aEBF) override {
        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME,
                    "Data task: sleeping for 1800 ms...");
        this_thread::sleep_for(milliseconds(1800));
        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME, "Data task: work completed");
        return EEBFResOk;
    }

    // Provide the framework with a copy of this task instance.
    shared_ptr<IEBFAsyncTask> Clone() const override {
        return make_shared<CDataAsyncTask>(*this);
    }

    // Called by EBF after Exec() finishes. Instead of the default completion
    // event, return our derived event with extra application-specific data.
    // The returned event is later delivered through the usual event mechanism.
    shared_ptr<IEBFAsyncTaskEvent> GetResult(
        EEBFResult aResult) const override {
        return make_shared<CDataCompletedEvent>(
            Name(), aResult, "Payload produced by CDataAsyncTask", 20261220u);
    }
};

class CTaskPendingConsumer : public IEBFAsyncTaskPendingEventConsumer {
public:
    CTaskPendingConsumer(IEBFramework& aEBF, const string& aName)
        : IEBFAsyncTaskPendingEventConsumer(aName), mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }
    ~CTaskPendingConsumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CEBFAsyncTaskPendingEvent&) {
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Task pending: %s", Name().c_str());
    }

private:
    IEBFramework& mEBF;
};

class CTaskStartedConsumer : public IEBFAsyncTaskStartedEventConsumer {
public:
    CTaskStartedConsumer(IEBFramework& aEBF, const string& aName)
        : IEBFAsyncTaskStartedEventConsumer(aName), mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }
    ~CTaskStartedConsumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CEBFAsyncTaskStartedEvent&) {
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Task started: %s", Name().c_str());
    }

private:
    IEBFramework& mEBF;
};

// Common helper for both completion consumers. It counts handled completion
// notifications and requests framework shutdown after both example tasks have
// reported their results.
class CCompletedConsumerBase {
protected:
    CCompletedConsumerBase(IEBFramework& aEBF,
                           const shared_ptr<atomic_uint32_t>& aCount)
        : mEBF(aEBF), mCompletedCount(aCount) {}

    // Exit() schedules framework shutdown after already queued events have
    // been processed. It is safe to request it from an event handler.
    void OnTaskCompleted() {
        if (++(*mCompletedCount) == 2) {
            LOG_INFO_NA(mEBF, EXM_PROJECT_NAME,
                        "Both tasks completed; request framework exit");
            mEBF.Exit();
        }
    }
    IEBFramework& mEBF;
    shared_ptr<atomic_uint32_t> mCompletedCount;
};

// Consumer subscribed only to the basic task's completion event. The task
// name is supplied to the base consumer class as a filter.
class CBasicCompletedConsumer : public IEBFAsyncTaskCompletedEventConsumer,
                                private CCompletedConsumerBase {
public:
    CBasicCompletedConsumer(IEBFramework& aEBF,
                            const shared_ptr<atomic_uint32_t>& aCount)
        : IEBFAsyncTaskCompletedEventConsumer(BASIC_TASK_NAME)
        , CCompletedConsumerBase(aEBF, aCount) {
        mEBF.SubscribeConsumer(this);
    }
    ~CBasicCompletedConsumer() override { mEBF.UnsubscribeConsumer(this); }

    // Completion handlers are called by the framework's event-processing
    // thread. Keep them short: do not perform long-running task work here.
    void HandleEvent(const CEBFAsyncTaskCompletedEvent& aEvent) override {
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Basic completion: result=%s",
                 StrEEBFResult[static_cast<int>(aEvent.Result())]);
        OnTaskCompleted();
    }
};

// Consumer for the second task. It receives the base completion-event
// interface, then checks whether the event is our custom derived type before
// accessing the additional payload.
class CDataCompletedConsumer : public IEBFAsyncTaskCompletedEventConsumer,
                               private CCompletedConsumerBase {
public:
    CDataCompletedConsumer(IEBFramework& aEBF,
                           const shared_ptr<atomic_uint32_t>& aCount)
        : IEBFAsyncTaskCompletedEventConsumer(DATA_TASK_NAME)
        , CCompletedConsumerBase(aEBF, aCount) {
        mEBF.SubscribeConsumer(this);
    }
    ~CDataCompletedConsumer() override { mEBF.UnsubscribeConsumer(this); }

    // The event arrives through the common completion-event interface. Check
    // its dynamic type before reading the custom string and uint32_t fields.
    void HandleEvent(const CEBFAsyncTaskCompletedEvent& aEvent) override {
        const CDataCompletedEvent* data =
            dynamic_cast<const CDataCompletedEvent*>(&aEvent);
        if (!data) {
            LOG_ERROR_NA(mEBF, EXM_PROJECT_NAME,
                         "Expected CDataCompletedEvent payload");
        } else {
            LOG_INFO(mEBF, EXM_PROJECT_NAME,
                     "Data completion: result=%s, message='%s', value=%u",
                     StrEEBFResult[static_cast<int>(data->Result())],
                     data->Message().c_str(), data->Value());
        }
        OnTaskCompleted();
    }
};

int main() {
    // Create the framework instance. The shared pointer owns it for the
    // lifetime of the consumers and the Run() thread.
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cerr << "Cannot create EBF!" << endl;
        return 1;
    }

    ebf->Logger().AddLogChannel(EEBFLogChannelConsole);

    // Both Completed consumers share one counter so the framework exits only
    // after both completion notifications have been handled.
    shared_ptr<atomic_uint32_t> completedCount =
        make_shared<atomic_uint32_t>(0);
    list<shared_ptr<IEBFEventConsumer>> consumers{
        make_shared<CTaskPendingConsumer>(*ebf, BASIC_TASK_NAME),
        make_shared<CTaskStartedConsumer>(*ebf, BASIC_TASK_NAME),
        make_shared<CTaskPendingConsumer>(*ebf, DATA_TASK_NAME),
        make_shared<CTaskStartedConsumer>(*ebf, DATA_TASK_NAME),
        make_shared<CBasicCompletedConsumer>(*ebf, completedCount),
        make_shared<CDataCompletedConsumer>(*ebf, completedCount)};
    (void)consumers;

    // Run() is a blocking event loop, so execute it on a dedicated thread.
    // Consumers must be subscribed before tasks are submitted, otherwise a
    // fast task could finish before its completion handler is registered.
    thread runThread([&ebf]() { ebf->Run(); });

    // Submit both tasks. EEBFResOk means the task was queued immediately;
    // EEBFResPending means it was accepted but must wait for an available
    // worker. Other statuses indicate that the submission was not accepted.
    const EEBFResult basicResult = ebf->ExecAsyncTask(CBasicAsyncTask());
    const EEBFResult dataResult = ebf->ExecAsyncTask(CDataAsyncTask());
    const bool basicAccepted =
        basicResult == EEBFResOk || basicResult == EEBFResPending;
    const bool dataAccepted =
        dataResult == EEBFResOk || dataResult == EEBFResPending;

    LOG_INFO(*ebf, EXM_PROJECT_NAME, "Basic task submission: %s",
             StrEEBFResult[static_cast<int>(basicResult)]);
    LOG_INFO(*ebf, EXM_PROJECT_NAME, "Data task submission: %s",
             StrEEBFResult[static_cast<int>(dataResult)]);

    // The consumers call Exit() after both tasks complete. Wait until the
    // framework's event loop has processed the exit request before returning.
    runThread.join();

    return (basicAccepted && dataAccepted) ? 0 : 1;
}
