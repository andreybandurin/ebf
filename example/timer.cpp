#include <chrono>
#include <thread>

#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"
#include "TEBFTimerEvent.hpp"

using namespace ebf;
using namespace std;
using namespace chrono;

// Receives expiration notifications for the "heartbeat" timer.
// HandleEvent() is called by the EBF event-processing thread.
class CTimerExpiredConsumer : public IEBFTimerExpiredEventConsumer {
public:
    explicit CTimerExpiredConsumer(IEBFramework& aEBF)
        : IEBFTimerExpiredEventConsumer("CEBFTimerExpiredEvent", "heartbeat")
        , mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }

    virtual ~CTimerExpiredConsumer() {
        mEBF.UnsubscribeConsumer(this);
    }

    void HandleEvent(const CEBFTimerExpiredEvent& aEvent) override {
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Timer %s expired",
                 aEvent.LogType().c_str());
    }

private:
    IEBFramework& mEBF;
};

int main() {
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cout << "Cannot create EBF!" << endl;
    } else {
        ebf->Logger().AddLogChannel(EEBFLogChannelConsole);
        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Start timer example");

        {
            // The consumer is subscribed before the event loop starts and
            // remains alive until Run() has finished processing events.
            CTimerExpiredConsumer consumer(*ebf);

            // Run() uses its default arguments and blocks until Exit().
            thread runThread([&ebf]() {
                LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                            "Running EBF processing...");
                ebf->Run();
                LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                            "Exit EBF processing");
            });

            // Fire the timer three times, 500 ms apart.
            ebf->StartTimer("heartbeat", 500, 3);

            // Demonstration-only wait: all timer notifications are processed
            // by the Run() thread. Two seconds provide a margin over the
            // expected 1.5 seconds for three expirations.
            this_thread::sleep_for(seconds(2));

            // Stop the event loop from the main thread after the expected
            // timer notifications have had enough time to be processed.
            ebf->Exit();
            runThread.join();
        }

        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Shutdown EBF");
        ebf->Shutdown();
        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Timer example completed");
    }

    return 0;
}
