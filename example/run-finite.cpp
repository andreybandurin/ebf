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

    ~CRunEventConsumer() override { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CRunEvent&) override {
        ++mCallCount;
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Event received; HandleEvent call #%u",
                 mCallCount);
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

        // Queue the first event before Run starts. The first Run call handles
        // it and then waits for the rest of its 1000 ms processing interval.
        ebf->SendEvent(CRunEvent());

        thread runThread([&ebf]() {
            steady_clock::time_point start = steady_clock::now();
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "First Run(1000) started");
            ebf->Run(1000);
            const long long elapsed =
                duration_cast<milliseconds>(steady_clock::now() - start)
                    .count();
            LOG_INFO(*ebf, EXM_PROJECT_NAME,
                     "First Run(1000) returned after %lld ms", elapsed);

            // The main thread sends the next event after 1030 ms from the
            // worker launch. The 30 ms margin is intended to let the first
            // Run finish before the second event is queued. It is a practical
            // timing margin, not inter-thread synchronization.
            start = steady_clock::now();
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Second Run(100) started");
            ebf->Run(100);
            const long long secondElapsed =
                duration_cast<milliseconds>(steady_clock::now() - start)
                    .count();
            LOG_INFO(*ebf, EXM_PROJECT_NAME,
                     "Second Run(100) returned after %lld ms", secondElapsed);
        });

        // Allow the first Run(1000) to finish, then queue another event for
        // the second Run(100) call in the same worker thread.
        this_thread::sleep_for(milliseconds(1030));
        ebf->SendEvent(CRunEvent());

        runThread.join();

        // Shut down EBF explicitly after both Run calls have returned.
        ebf->Shutdown();
    }

    return result;
}
