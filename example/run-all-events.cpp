#include <iostream>
#include <memory>
#include <string>

#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"
#include "TEBFEvent.hpp"

using namespace ebf;
using namespace std;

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

        // Both consumers subscribe to the same event type. Each event is
        // delivered to both consumers before Run(ALL) returns.
        CRunEventConsumer consumer1(*ebf, "Consumer #1");
        CRunEventConsumer consumer2(*ebf, "Consumer #2");

        ebf->SendEvent(CRunEvent());
        ebf->SendEvent(CRunEvent());
        ebf->SendEvent(CRunEvent());

        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                    "Run(ALL): process all three queued events");
        ebf->Run(EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN);

        // Three events delivered to two consumers produce six callbacks.
        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                    "Expected result: three events and six HandleEvent calls");

        // Complete the framework lifecycle before destroying its instance.
        ebf->Shutdown();
    }

    return result;
}
