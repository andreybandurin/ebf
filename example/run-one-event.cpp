#include <iostream>
#include <memory>
#include <string>

#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"
#include "TEBFEvent.hpp"

using namespace ebf;
using namespace std;

// A single event type is used for both Run(ONE) calls.
EBF_DECLARE_EVENT(CRunEvent, IRunEventConsumer)

class CRunEventConsumer : public IRunEventConsumer {
public:
    CRunEventConsumer(IEBFramework& aEBF, const string& aName)
        : mEBF(aEBF), mName(aName) {
        mEBF.SubscribeConsumer(this);
    }

    ~CRunEventConsumer() override {
        mEBF.UnsubscribeConsumer(this);
    }

    void HandleEvent(const CRunEvent&) override {
        // The counter is shared by both consumer instances, so the log shows
        // the total number of callbacks made during this example.
        ++sCallCount;
        LOG_INFO(mEBF, EXM_PROJECT_NAME,
                 "%s received event; HandleEvent call #%u",
                 mName.c_str(), sCallCount);
    }

private:
    IEBFramework& mEBF;
    const string mName;
    static unsigned int sCallCount;
};

unsigned int CRunEventConsumer::sCallCount = 0;

int main() {
    int result = 0;
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cerr << "Cannot create EBF!" << endl;
        result = 1;
    } else {
        ebf->Logger().AddLogChannel(EEBFLogChannelConsole);

        // Both consumers subscribe to the same event type. Every queued event
        // is therefore delivered to both consumers during one Run iteration.
        CRunEventConsumer consumer1(*ebf, "Consumer #1");
        CRunEventConsumer consumer2(*ebf, "Consumer #2");

        ebf->SendEvent(CRunEvent());
        ebf->SendEvent(CRunEvent());

        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                    "First Run(ONE): one queued event should be processed");
        ebf->Run(EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN);

        // The second event remains queued because the first Run call processes
        // one event, not one consumer callback.
        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                    "Second Run(ONE): process the remaining queued event");
        ebf->Run(EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN);

        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                    "Expected result: two events and four HandleEvent calls");

        // Complete the framework lifecycle before destroying its instance.
        ebf->Shutdown();
    }

    return result;
}
