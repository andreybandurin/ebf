#include <atomic>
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

using namespace std;
using namespace chrono;

namespace {
const char* const BASIC_TASK_NAME = "async-task-basic";
const char* const DATA_TASK_NAME = "async-task-with-result-data";

class CBasicAsyncTask : public IEBFAsyncTask {
public:
    CBasicAsyncTask()
        : IEBFAsyncTask(BASIC_TASK_NAME, EEBFTaskPriNormal,
                        EBF_NO_WATCHDOG) {}
    EEBFResult Exec(IEBFramework& aEBF) override {
        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME, "Basic task: sleeping for 1200 ms...");
        this_thread::sleep_for(milliseconds(1200));
        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME, "Basic task: work completed");
        return EEBFResOk;
    }
    shared_ptr<IEBFAsyncTask> Clone() const override {
        return make_shared<CBasicAsyncTask>(*this);
    }
};

class CDataCompletedEvent : public CEBFAsyncTaskCompletedEvent {
public:
    CDataCompletedEvent(const string& aName, EEBFResult aResult,
                        const string& aMessage, uint32_t aValue)
        : CEBFAsyncTaskCompletedEvent(aName, aResult)
        , mMessage(aMessage), mValue(aValue) {}
    const string& Message() const { return mMessage; }
    uint32_t Value() const { return mValue; }
    shared_ptr<IEBFEvent> Clone() const override {
        return make_shared<CDataCompletedEvent>(*this);
    }
private:
    string mMessage;
    uint32_t mValue;
};

class CDataAsyncTask : public IEBFAsyncTask {
public:
    CDataAsyncTask()
        : IEBFAsyncTask(DATA_TASK_NAME, EEBFTaskPriNormal,
                        EBF_NO_WATCHDOG) {}
    EEBFResult Exec(IEBFramework& aEBF) override {
        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME, "Data task: sleeping for 1800 ms...");
        this_thread::sleep_for(milliseconds(1800));
        LOG_INFO_NA(aEBF, EXM_PROJECT_NAME, "Data task: work completed");
        return EEBFResOk;
    }
    shared_ptr<IEBFAsyncTask> Clone() const override {
        return make_shared<CDataAsyncTask>(*this);
    }
    shared_ptr<IEBFAsyncTaskEvent> GetResult(EEBFResult aResult) const override {
        return make_shared<CDataCompletedEvent>(
            Name(), aResult, "Payload produced by CDataAsyncTask", 20261220u);
    }
};

class CCompletedConsumerBase {
protected:
    CCompletedConsumerBase(IEBFramework& aEBF,
                           const shared_ptr<atomic_uint32_t>& aCount)
        : mEBF(aEBF), mCompletedCount(aCount) {}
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

class CBasicCompletedConsumer : public IEBFAsyncTaskCompletedEventConsumer,
                                private CCompletedConsumerBase {
public:
    CBasicCompletedConsumer(IEBFramework& aEBF,
                            const shared_ptr<atomic_uint32_t>& aCount)
        : IEBFAsyncTaskCompletedEventConsumer(BASIC_TASK_NAME),
          CCompletedConsumerBase(aEBF, aCount) {
        mEBF.SubscribeConsumer(this);
    }
    ~CBasicCompletedConsumer() override { mEBF.UnsubscribeConsumer(this); }
    void HandleEvent(const CEBFAsyncTaskCompletedEvent& aEvent) override {
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Basic completion: result=%s",
                 StrEEBFResult[static_cast<int>(aEvent.Result())]);
        OnTaskCompleted();
    }
};

class CDataCompletedConsumer : public IEBFAsyncTaskCompletedEventConsumer,
                               private CCompletedConsumerBase {
public:
    CDataCompletedConsumer(IEBFramework& aEBF,
                           const shared_ptr<atomic_uint32_t>& aCount)
        : IEBFAsyncTaskCompletedEventConsumer(DATA_TASK_NAME),
          CCompletedConsumerBase(aEBF, aCount) {
        mEBF.SubscribeConsumer(this);
    }
    ~CDataCompletedConsumer() override { mEBF.UnsubscribeConsumer(this); }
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
}  // namespace

int main() {
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());
    if (!ebf) {
        cerr << "Cannot create EBF!" << endl;
        return 1;
    }
    ebf->Logger().AddLogChannel(EEBFLogChannelConsole);

    shared_ptr<atomic_uint32_t> completedCount =
        make_shared<atomic_uint32_t>(0);
    CBasicCompletedConsumer basicConsumer(*ebf, completedCount);
    CDataCompletedConsumer dataConsumer(*ebf, completedCount);

    thread runThread([&ebf]() { ebf->Run(); });
    const EEBFResult basicResult = ebf->ExecAsyncTask(CBasicAsyncTask());
    const EEBFResult dataResult = ebf->ExecAsyncTask(CDataAsyncTask());
    LOG_INFO(*ebf, EXM_PROJECT_NAME, "Basic task submission: %s",
             StrEEBFResult[static_cast<int>(basicResult)]);
    LOG_INFO(*ebf, EXM_PROJECT_NAME, "Data task submission: %s",
             StrEEBFResult[static_cast<int>(dataResult)]);

    runThread.join();
    const bool basicAccepted =
        basicResult == EEBFResOk || basicResult == EEBFResPending;
    const bool dataAccepted =
        dataResult == EEBFResOk || dataResult == EEBFResPending;
    return (basicAccepted && dataAccepted) ? 0 : 1;
}
