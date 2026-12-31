#include <chrono>
#include <iostream>
#include <memory>

#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"
#include "TEBFEvent.hpp"

using namespace ebf;
using namespace std;
using namespace chrono;

EBF_DECLARE_EVENT(CPauseResumeFiniteEvent,
                  IPauseResumeFiniteEventConsumer)

class CPauseResumeFiniteEventConsumer
    : public IPauseResumeFiniteEventConsumer {
public:
    CPauseResumeFiniteEventConsumer() : mEventCount(0) {}

    void HandleEvent(const CPauseResumeFiniteEvent&) override {
        ++mEventCount;
    }

    unsigned int EventCount() const { return mEventCount; }

private:
    unsigned int mEventCount;
};

int main() {
    int result = 0;
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cerr << "Cannot create EBF!" << endl;
        result = 1;
    } else {
        ebf->Logger().AddLogChannel(EEBFLogChannelConsole);
        CPauseResumeFiniteEventConsumer consumer;
        ebf->SubscribeConsumer(&consumer);

        // Queue one event, then pause before entering the finite Run().
        ebf->SendEvent(CPauseResumeFiniteEvent());
        ebf->Pause();

        const auto firstRunStart = steady_clock::now();
        EEBFResult firstRunResult = ebf->Run(500);
        const auto firstRunDuration =
            duration_cast<milliseconds>(steady_clock::now() - firstRunStart)
                .count();

        LOG_INFO(*ebf, EXM_PROJECT_NAME,
                 "Run(500) while paused returned %s after %lld ms; callbacks: %u",
                 StrEEBFResult(firstRunResult),
                 static_cast<long long>(firstRunDuration),
                 consumer.EventCount());

        if (firstRunResult != EEBFResOk || consumer.EventCount() != 0) {
            result = 1;
        }

        // Resume does not itself process queued events. A subsequent finite
        // Run() dispatches the event and then waits for its 100 ms timeout.
        ebf->Resume();

        const auto secondRunStart = steady_clock::now();
        EEBFResult secondRunResult = ebf->Run(100);
        const auto secondRunDuration =
            duration_cast<milliseconds>(steady_clock::now() - secondRunStart)
                .count();

        LOG_INFO(*ebf, EXM_PROJECT_NAME,
                 "Run(100) after Resume returned %s after %lld ms; callbacks: %u",
                 StrEEBFResult(secondRunResult),
                 static_cast<long long>(secondRunDuration),
                 consumer.EventCount());

        if (secondRunResult != EEBFResOk || consumer.EventCount() != 1) {
            result = 1;
        }

        ebf->Shutdown();
    }

    return result;
}
