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

class CAnyEventConsumer : public IEBFEventConsumer {
public:
    CAnyEventConsumer(IEBFramework& aEBF)
        : IEBFEventConsumer("CAnyTimerConsumer"), mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CAnyEventConsumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const IEBFEvent& aEvent) override {
        try {
            const auto& timerEvent(dynamic_cast<const IEBFTimerEvent&>(aEvent));

            if (dynamic_cast<const CEBFTimerStartedEvent*>(&aEvent)) {
                LOG_INFO(mEBF, EXM_PROJECT_NAME, "Timer %s started",
                         timerEvent.LogType().c_str());
            } else if (dynamic_cast<const CEBFTimerExpiredEvent*>(&aEvent)) {
                LOG_INFO(mEBF, EXM_PROJECT_NAME, "Timer %s expired",
                         timerEvent.LogType().c_str());
            } else {
                LOG_INFO(mEBF, EXM_PROJECT_NAME, "Timer event %s received",
                         timerEvent.LogType().c_str());
            }
        } catch (...) {
            LOG_INFO(mEBF, EXM_PROJECT_NAME, "Event %s received",
                     aEvent.LogType().c_str());
        }
    }

protected:
    IEBFramework& mEBF;
};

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
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Timer %s expired",
                 aEvent.LogType().c_str());
    }

protected:
    IEBFramework& mEBF;
};

int main() {
    {
#if defined(_WIN32) || defined(_WIN64)
        timeBeginPeriod(1);
#endif
        shared_ptr<IEBFramework> ebf(IEBFramework::Create());

        if (!ebf) {
            cout << "Cannot create EBF!" << endl;
        } else {
            shared_ptr<thread> mainThread =
                make_shared<thread>([&ebf]() { ebf->Run(); });

            LOG_INFO((*ebf), EXM_PROJECT_NAME, "Start %s app...",
                     EXM_PROJECT_NAME);

            list<shared_ptr<IEBFEventConsumer>> consumers{
                make_shared<CTimerStartedConsumer>(*ebf, "T1"),
                make_shared<CTimerExpiredConsumer>(*ebf, "T2"),
                make_shared<CAnyEventConsumer>(*ebf)};
            (void)consumers;

            ebf->StartTimer("T1", 400, 1);
            ebf->StartTimer("T2", 300, 2);

            this_thread::sleep_for(milliseconds(700));
            ebf->Exit();

            mainThread->join();
            LOG_INFO((*ebf), EXM_PROJECT_NAME, "Close %s app...",
                     EXM_PROJECT_NAME);
        }
    }

    this_thread::sleep_for(chrono::milliseconds(10));

#if defined(_WIN32) || defined(_WIN64)
    timeEndPeriod(1);
#endif

    return 0;
}
