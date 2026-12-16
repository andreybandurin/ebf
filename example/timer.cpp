#include <chrono>
#include <list>
#include <thread>

#include "IEBFLogger.hpp"
#include "IEBFTimerEvent.hpp"
#include "IEBFramework.hpp"

#if defined(_WIN32) || defined(_WIN64)
#pragma comment(lib, "winmm.lib")
// clang-format off
#include <windows.h>
#include <mmsystem.h>
// clang-format on
#endif

using namespace std;
using namespace chrono;

/*
 * CTimerStartedConsumer is intended to be notified upon CEBFTimerStartedEvent
 * event. Appropriate HandleEvent function is declared as pure-virtual in
 * CEBFTimerStartedEventConsumer and is implemented here in
 * CTimerStartedConsumer. HandleEvent() method is called by IEBFramework::Run()
 * upon CEBFTimerStartedEvent. Restriction: CTimerStartedConsumer::HandleEvent
 * must not perform long-term operations. Members: const std::string& Type()
 * const: returns name of the related event class virtual const std::string
 * LogType() const: returns extended name of the relatyed event class (use it
 * for logging) virtual void HandleEvent(const CEBFTimerStartedEvent&): handles
 * CEBFTimerStartedEvent event and log it.
 *
 * CTimerExpiredConsumer does actually the same for CEBFTimerExpiredEvent
 *
 * Classes names don't obey to any restriction and are up to the user
 */

class CTimerStartedConsumer : public CEBFTimerStartedEventConsumer {
public:
    CTimerStartedConsumer(IEBFramework& aEBF, const std::string& aName)
        : CEBFTimerStartedEventConsumer(aName), mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CTimerStartedConsumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CEBFTimerStartedEvent& aEvent) override {
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Timer %s started",
                 aEvent.LogType().c_str());
    }

protected:
    IEBFramework& mEBF;
};

class CTimerExpiredConsumer : public CEBFTimerExpiredEventConsumer {
public:
    CTimerExpiredConsumer(IEBFramework& aEBF, const std::string& aName)
        : CEBFTimerExpiredEventConsumer(aName), mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CTimerExpiredConsumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CEBFTimerExpiredEvent& aEvent) override {
        static uint32_t t2ExpirationCounter = 0;

        if (Name() == "T2") {
            if (2 == ++t2ExpirationCounter) {
                // According to the example logic the main thread completed its
                // task (the lates event is the 2nd Expired event for 'T2"
                // timer) and therefore Run() can complete as well.
                // Note: call of Exit() method inside of a method called by
                // Run() is safe as well as the calling it from everythere
                LOG_INFO(mEBF, EXM_PROJECT_NAME,
                         "Timer %s expired 2nd time, exit!",
                         aEvent.LogType().c_str());
                mEBF.Exit();
            } else {
                LOG_INFO(mEBF, EXM_PROJECT_NAME, "Timer %s expired 1st time",
                         aEvent.LogType().c_str());
            }
        } else {
            LOG_INFO(mEBF, EXM_PROJECT_NAME, "Timer %s expired",
                     aEvent.LogType().c_str());
        }
    }

protected:
    IEBFramework& mEBF;
};

int main() {
    {
#if defined(_WIN32) || defined(_WIN64)
        timeBeginPeriod(1);
#endif
        // Create EBF
        shared_ptr<IEBFramework> ebf(IEBFramework::Create());

        if (!ebf) {
            cout << "Cannot create EBF!" << endl;
        } else {
            // Add logging to cout
            ebf->Logger().AddLogChannel(EEBFLogChannelConsole);
            LOG_INFO(*ebf, EXM_PROJECT_NAME, "Start %s app...",
                     EXM_PROJECT_NAME);

            // We call Run() without additional parameters; in this case Run()
            // is blocking so a dedicated thread is required
            shared_ptr<thread> runThread = make_shared<thread>([&ebf]() {
                LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                            "Running EBF processing...");
                ebf->Run();
                LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Exit EBF processing");
            });

            // Consumers list. No more actions are planned for the consumers;
            // just instance creation of each one is enough
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Create consumers");
            list<shared_ptr<IEBFEventConsumer>> consumers{
                make_shared<CTimerStartedConsumer>(*ebf, "T1"),
                make_shared<CTimerExpiredConsumer>(*ebf, "T2")};
            (void)consumers;

            // Start timer T1, repeat: once, timeout: 400 ms
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Start timer T1, once, 400 ms");
            ebf->StartTimer("T1", 400, 1);
            // Start timer T1, repeat: twice, timeout: 300 ms
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                        "Start timer T1, twice, 300 ms");
            ebf->StartTimer("T2", 300, 2);

            // We should not call IEBFramework::Exit() directly here immediately
            // because the events processing itself is being performed by
            // IEBFramework::Run() method in the dedicated thread.
            // Instead, we call Exit() after last timer expiration to be sure
            // all the previous events have already been processed

            runThread->join();
            LOG_INFO((*ebf), EXM_PROJECT_NAME, "Close %s app...",
                     EXM_PROJECT_NAME);
        }
    }

#if defined(_WIN32) || defined(_WIN64)
    timeEndPeriod(1);
#endif

    return 0;
}
