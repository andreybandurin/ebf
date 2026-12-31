#include <chrono>
#include <iostream>
#include <memory>
#include <thread>

#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"
#include "TEBFEvent.hpp"

using namespace ebf;
using namespace std;
using namespace chrono;

EBF_DECLARE_EVENT(CRunEvent, IRunEventConsumer)

class CRunEventConsumer : public IRunEventConsumer {
public:
    explicit CRunEventConsumer(IEBFramework& aEBF) : mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }

    ~CRunEventConsumer() override {
        mEBF.UnsubscribeConsumer(this);
    }

    void HandleEvent(const CRunEvent&) override {
        ++mCallCount;
        LOG_INFO(mEBF, EXM_PROJECT_NAME,
                 "Application event received; callback #%u", mCallCount);
    }

private:
    IEBFramework& mEBF;
    unsigned int mCallCount = 0;
};

int main() {
    int result = 0;
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cerr << "Cannot create EBF!" << endl;
        result = 1;
    } else {
        ebf->Logger().AddLogChannel(EEBFLogChannelConsole);
        CRunEventConsumer consumer(*ebf);

        // Run() without a timeout is a continuous, blocking event loop.
        // Run it on a worker thread so the application thread can continue
        // producing events and decide when the framework should stop.
        thread runThread([&ebf]() {
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                        "Starting the continuous EBF event loop");
            ebf->Run();
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                        "The EBF event loop has returned");
        });

        // In a typical application, events are produced by application work
        // while the framework dispatches them on its Run thread.
        for (unsigned int i = 1; i <= 3; ++i) {
            this_thread::sleep_for(milliseconds(100));
            LOG_INFO(*ebf, EXM_PROJECT_NAME,
                     "Application sends event #%u", i);
            ebf->SendEvent(CRunEvent());
        }

        // Exit queues an internal command behind already queued events.
        // The Run thread processes the pending events and then returns.
        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Requesting graceful Run exit");
        ebf->Exit();
        runThread.join();

        // Shut down EBF explicitly before its owning pointer is destroyed.
        ebf->Shutdown();
    }

    return result;
}
