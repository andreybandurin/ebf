#include <chrono>
#include <condition_variable>
#include <functional>
#include <thread>
#include <vector>

#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"
#include "TEBFEvent.hpp"

#if defined(_WIN32) || defined(_WIN64)
#pragma comment(lib, "winmm.lib")
// clang-format off
#include <windows.h>
#include <mmsystem.h>
// clang-format on
#endif

using namespace std;
using namespace chrono;

void secondThreadExec(IEBFramework& aEBF);

// Example events declaration
EBF_DECLARE_EVENT(CEvent1, IEvent1Consumer)
EBF_DECLARE_DATA_EVENT(CDataEvent1, IDataEvent1Consumer, std::string)
// Service events declaration
EBF_DECLARE_EVENT(CEventExitSecondThread, IEventExitSecondThreadConsumer)
EBF_DECLARE_EVENT(CEventSecondThreadCompleted,
                  IEventSecondThreadCompletedConsumer)

class CAnyEventConsumer : public IEBFEventConsumer {
public:
    CAnyEventConsumer(IEBFramework& aEBF, const std::string& aConsumerName)
        : IEBFEventConsumer("CAnyEventConsumer")
        , mEBF(aEBF)
        , mConsumerName(aConsumerName) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CAnyEventConsumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const IEBFEvent& aEvent) override {
        try {
            LOG_INFO(mEBF, EXM_PROJECT_NAME,
                     "Consumer: %s, CEvent11 %s received",
                     mConsumerName.c_str(), aEvent.LogType().c_str());
        } catch (...) {}
        try {
            LOG_INFO(mEBF, EXM_PROJECT_NAME,
                     "Consumer: %s, CDataEvent1 %s received, data: %s",
                     mConsumerName.c_str(), aEvent.LogType().c_str(),
                     dynamic_cast<const CDataEvent1&>(aEvent).Data().c_str());
        } catch (...) {}
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Consumer: %s, IEBFEvent %s received",
                 mConsumerName.c_str(), aEvent.LogType().c_str());
    }

protected:
    IEBFramework& mEBF;
    const std::string mConsumerName;
};

class CEvent1Consumer : public IEvent1Consumer {
public:
    CEvent1Consumer(IEBFramework& aEBF, const std::string& aConsumerName)
        : mEBF(aEBF), mConsumerName(aConsumerName) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CEvent1Consumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CEvent1& aEvent) override {
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Consumer: %s, event1 %s received",
                 mConsumerName.c_str(), aEvent.LogType().c_str());
    }

protected:
    IEBFramework& mEBF;
    const std::string mConsumerName;
};

class CDataEvent1Consumer : public IDataEvent1Consumer {
public:
    CDataEvent1Consumer(IEBFramework& aEBF, const std::string& aConsumerName)
        : mEBF(aEBF), mConsumerName(aConsumerName) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CDataEvent1Consumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CDataEvent1& aEvent) override {
        LOG_INFO(mEBF, EXM_PROJECT_NAME,
                 "Consumer: %s, data event %s received, data: %s",
                 mConsumerName.c_str(), aEvent.LogType().c_str(),
                 aEvent.Data().c_str());
    }

protected:
    IEBFramework& mEBF;
    const std::string mConsumerName;
};

template <typename Event, typename Consumer>
class TThreadEventConsumer : public Consumer {
public:
    TThreadEventConsumer(IEBFramework& aEBF, bool& aWakeUp,
                         condition_variable& aWakeUpCnd, mutex& aWakeUpMtx)
        : mEBF(aEBF)
        , mWakeUp(aWakeUp)
        , mWakeUpCnd(aWakeUpCnd)
        , mWakeUpMtx(aWakeUpMtx) {
        mEBF.SubscribeConsumer(this);
    }
    ~TThreadEventConsumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const Event& aEvent) override {
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Event %s received, exit",
                 aEvent.LogType().c_str());
        unique_lock<mutex> lock(mWakeUpMtx);
        (void)lock;

        mWakeUp = true;
        mWakeUpCnd.notify_one();
    }

protected:
    IEBFramework& mEBF;
    bool& mWakeUp;
    condition_variable& mWakeUpCnd;
    mutex& mWakeUpMtx;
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
            bool wakeUp(false);
            mutex wakeUpMtx;
            condition_variable wakeUpCnd;
            shared_ptr<thread> mainThread =
                make_shared<thread>([&ebf]() { ebf->Run(); });

            ebf->Logger().AddLogChannel(EEBFLogChannelConsole);
            LOG_INFO((*ebf), EXM_PROJECT_NAME, "Start %s app...",
                     EXM_PROJECT_NAME);

            shared_ptr<thread> eventThread =
                make_shared<thread>([&ebf]() { secondThreadExec(*ebf); });

            auto event1Consumer = make_shared<CEvent1Consumer>(*ebf, "First");
            auto dataEvent1Consumer =
                make_shared<CDataEvent1Consumer>(*ebf, "First");
            //            auto anyEventConsumer =
            //                make_shared<CAnyEventConsumer>(*ebf, "First");
            auto secondThreadCompletedEventConsumer = make_shared<
                TThreadEventConsumer<CEventSecondThreadCompleted,
                                     IEventSecondThreadCompletedConsumer>>(
                *ebf, wakeUp, wakeUpCnd, wakeUpMtx);
            (void)dataEvent1Consumer;
            //            (void)anyEventConsumer;
            (void)secondThreadCompletedEventConsumer;

            ebf->SendEvent(CEvent1());
            ebf->SendEvent(CEvent1(event1Consumer.get()));
            ebf->SendEvent(CEventExitSecondThread());

            LOG_INFO(
                (*ebf), EXM_PROJECT_NAME,
                "Waiting for second thread completed event (wakeUp: %d) ...",
                wakeUp);
            {
                unique_lock<mutex> lock(wakeUpMtx);
                (void)lock;

                wakeUpCnd.wait(lock, [&] { return wakeUp; });
                wakeUp = false;
                LOG_INFO_NA((*ebf), EXM_PROJECT_NAME, "Got event!");
            }
            ebf->Exit();

            mainThread->join();
            eventThread->join();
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

void secondThreadExec(IEBFramework& aEBF) {
    bool wakeUp(false);
    mutex wakeUpMtx;
    condition_variable wakeUpCnd;
    auto event1Consumer = make_shared<CEvent1Consumer>(aEBF, "Second");
    auto dataEvent1Consumer = make_shared<CDataEvent1Consumer>(aEBF, "Second");
    //    auto anyEventConsumer = make_shared<CAnyEventConsumer>(aEBF,
    //    "SecondSecond");
    auto exitSecondThreadEventConsumer =
        make_shared<TThreadEventConsumer<CEventExitSecondThread,
                                         IEventExitSecondThreadConsumer>>(
            aEBF, wakeUp, wakeUpCnd, wakeUpMtx);
    (void)event1Consumer;
    //    (void)anyEventConsumer;
    (void)exitSecondThreadEventConsumer;

    aEBF.SendEvent(CDataEvent1("string1"));
    aEBF.SendEvent(CDataEvent1("string2", dataEvent1Consumer.get()));
    aEBF.SendEvent(CEventSecondThreadCompleted());

    LOG_INFO((aEBF), EXM_PROJECT_NAME,
             "Waiting for thread exit event (wakeUp: %d) ...", wakeUp);
    {
        unique_lock<mutex> lock(wakeUpMtx);
        (void)lock;

        wakeUpCnd.wait(lock, [&] { return wakeUp; });
        wakeUp = false;
        LOG_INFO_NA((aEBF), EXM_PROJECT_NAME, "Got event!");
    }
}
