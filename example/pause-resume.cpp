#include <condition_variable>
#include <iostream>
#include <memory>
#include <mutex>
#include <thread>

#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"
#include "TEBFEvent.hpp"

using namespace ebf;
using namespace std;

EBF_DECLARE_EVENT(CPauseResumeEvent, IPauseResumeEventConsumer)

struct CPauseResumeState {
    mutex Mtx;
    condition_variable Cnd;
    unsigned int EventCount = 0;
};

class CPauseResumeEventConsumer : public IPauseResumeEventConsumer {
public:
    CPauseResumeEventConsumer(IEBFramework& aEBF,
                              CPauseResumeState& aState)
        : mEBF(aEBF), mState(aState) {
        mEBF.SubscribeConsumer(this);
    }

    ~CPauseResumeEventConsumer() override {
        mEBF.UnsubscribeConsumer(this);
    }

    void HandleEvent(const CPauseResumeEvent&) override {
        bool pauseRequested = false;

        {
            lock_guard<mutex> lock(mState.Mtx);
            pauseRequested = (mState.EventCount == 0);
        }

        // Pause from inside the first callback. Run() will finish this
        // callback, then stop dispatching until Resume() is requested.
        if (pauseRequested) {
            mEBF.Pause();
        }

        {
            lock_guard<mutex> lock(mState.Mtx);
            ++mState.EventCount;
            LOG_INFO(mEBF, EXM_PROJECT_NAME,
                     "Event handled; total callbacks: %u",
                     mState.EventCount);
        }
        mState.Cnd.notify_all();
    }

private:
    IEBFramework& mEBF;
    CPauseResumeState& mState;
};

int main() {
    int result = 0;
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cerr << "Cannot create EBF!" << endl;
        result = 1;
    } else {
        ebf->Logger().AddLogChannel(EEBFLogChannelConsole);

        CPauseResumeState state;
        {
            CPauseResumeEventConsumer consumer(*ebf, state);

            // The condition variable is used only to make this example's
            // demonstration deterministic. A normal application does not
            // need this extra synchronization just to call Pause()/Resume().
            thread runThread([&ebf]() {
                LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                            "Starting the continuous event loop");
                ebf->Run();
                LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                            "The event loop has returned");
            });

            // The first callback pauses the framework from the Run thread.
            ebf->SendEvent(CPauseResumeEvent());

            bool firstEventHandled = false;
            {
                unique_lock<mutex> lock(state.Mtx);
                firstEventHandled = state.Cnd.wait_for(
                    lock, chrono::seconds(2),
                    [&state]() { return state.EventCount == 1; });
            }

            if (firstEventHandled) {
                LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                            "Framework is paused; queueing two more events");
                ebf->SendEvent(CPauseResumeEvent());
                ebf->SendEvent(CPauseResumeEvent());

                // No callbacks are dispatched while paused. Resume() wakes
                // Run(), which continues processing the queued events.
                ebf->Resume();

                unique_lock<mutex> lock(state.Mtx);
                const bool allEventsHandled = state.Cnd.wait_for(
                    lock, chrono::seconds(2),
                    [&state]() { return state.EventCount == 3; });
                if (!allEventsHandled) {
                    result = 1;
                }
            } else {
                cerr << "Timed out waiting for the first event!" << endl;
                result = 1;
                ebf->Abort();
            }

            if (result == 0) {
                LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                            "All queued events were handled; exiting");
                ebf->Exit();
            } else {
                ebf->Abort();
            }

            runThread.join();
        }

        // Complete managed shutdown before the framework pointer is released.
        ebf->Shutdown();
    }

    return result;
}
