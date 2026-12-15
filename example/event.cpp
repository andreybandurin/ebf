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

/*
 * Macros:
 *  EBF_DECLARE_EVENT ( CEventNNN, IEventNNNConsumer )
 *  EBF_DECLARE_DATA_EVENT ( CDataEventNNN, IDataEventNNNConsumer, TData )
 *
 * These macros define user-specific events along w/ its cnosumers classes
 *
 * CEventNNN class is provided to be sent by appropriate IEBFramework::SendEvent
 * method. CEventNNN classes are self-sufficient; please avoid any usage of
 * CEventNNN-derived classes for EBF.
 * Members:
 *  const std::string& Type() const: returns name of the class
 *  virtual const std::string LogType() const: returns extended name of the
 * class (use it for logging)
 *  const IEBFEventConsumer* Consumer() const: returns const pointer to consumer
 * that has been provided while the event creation (if any). This mechanism is
 * intended to deliver the event for the specified consumer only.
 *
 * CDataEventNNN class is an extantion of CEvent to pass data against with the
 * event It has the same behavior, restriction and appropriate consumer as
 * CEvent ones. The passed data have type TData; macro doesn't declare this type
 * so it must be defined before.
 * Additional memners:
 *  TData& Data(): returns lvalue-reference to the event data
 *  const TData& Data() const: returns const reference to the event data
 *
 * IEventNNNConsumer is intended to be notified upon CEvent1 event.
 * Appropriate HandleEvent function is declared as pure-virtual in
 * IEventNNNConsumer and must be implemented by the user in a derived class.
 * HandleEvent method is called by IEBFramework::Run() upon CEvent1.
 * Restriction:
 * CEvent1Consumer::HandleEvent must not perform long-term operations
 * Members:
 *  const std::string& Type() const: returns name of the related event class
 *  virtual const std::string LogType() const: returns extended name of the
 * relatyed event class (use it for logging)
 *  virtual void HandleEvent(const CEventNNN&) = 0: pure-virtual method to be
 * implemented in a derived class to process the related CEventNNN event
 *
 * Classes names don't obey to any restriction and are up to the user
 *
 * See example events declaration below.
 * Please specify event and its consumer class name in EBF_DECLARE_EVENT
 * Please specify event, its consumer and data class name in
 * EBF_DECLARE_DATA_EVENT. TData type must have a (possible implecit) copy
 * constructor. That means, in particular, most built-in types can serve as
 * TData
 */

// Example event data declaration
struct EXMData {
    string mString;
    uint32_t mUint32;
};

// Example events declaration
EBF_DECLARE_EVENT(CEvent1, IEvent1Consumer)
EBF_DECLARE_DATA_EVENT(CDataEvent2, IDataEvent2Consumer, std::string)
EBF_DECLARE_DATA_EVENT(CDataEvent3, IDataEvent3Consumer, EXMData)
// 'Exit' event declaration
EBF_DECLARE_EVENT(CEventExit, IEventExitConsumer)

// Implement consumer class for CEvent1
class CEvent1Consumer : public IEvent1Consumer {
public:
    // Provide EBF& and the name of consumerfor logging inside
    // It's not required by EBF and intended here for the example needs
    CEvent1Consumer(IEBFramework& aEBF, const string& aConsumer)
        : mEBF(aEBF), mConsumerName(aConsumer) {
        // Auto subscribe the consumer
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CEvent1Consumer() {
        // Auto unsubscribe the consumer
        mEBF.UnsubscribeConsumer(this);
    }

    // CEvent1 processing is here
    void HandleEvent(const CEvent1& aEvent) override {
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Consumer: %s, event %s received",
                 mConsumerName.c_str(), aEvent.LogType().c_str());
    }

protected:
    IEBFramework& mEBF;
    const string mConsumerName;
};

// Implement consumer class for CDataEvent2
class CDataEvent2Consumer : public IDataEvent2Consumer {
public:
    CDataEvent2Consumer(IEBFramework& aEBF) : mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CDataEvent2Consumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CDataEvent2& aEvent) override {
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Event %s received, data: %s",
                 aEvent.LogType().c_str(), aEvent.Data().c_str());
    }

protected:
    IEBFramework& mEBF;
};

// Implement consumer class for CDataEvent3
class CDataEvent3Consumer : public IDataEvent3Consumer {
public:
    CDataEvent3Consumer(IEBFramework& aEBF) : mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CDataEvent3Consumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CDataEvent3& aEvent) override {
        LOG_INFO(mEBF, EXM_PROJECT_NAME, "Event %s received, data: { %s, %d }",
                 aEvent.LogType().c_str(), aEvent.Data().mString.c_str(),
                 aEvent.Data().mUint32);
    }

protected:
    IEBFramework& mEBF;
};

// Implement consumer class for CEventExit
class CEventExitConsumer : public IEventExitConsumer {
public:
    CEventExitConsumer(IEBFramework& aEBF) : mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CEventExitConsumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CEventExit&) override {
        LOG_INFO_NA(mEBF, EXM_PROJECT_NAME, "Exit received!");
        // According to the example logic the main thread completed its task
        // and therefore Run() can complete as well
        // Note: call of Exit() method inside of a method called by Run() is
        // safe as well as the calling it from everythere
        mEBF.Exit();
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
            ebf->Logger().SetComponentSeverity("EBF", EEBFLogSeverityTrace);
            // Add logging to cout
            ebf->Logger().AddLogChannel(EEBFLogChannelConsole);
            LOG_INFO((*ebf), EXM_PROJECT_NAME, "Start %s app...",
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
            // just instance creation of each one is enough Note: we create 2
            // instance of CEvent1 consumer to demostrate every one receives the
            // event
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Create consumers");
            vector<shared_ptr<IEBFEventConsumer>> consumers{
                make_shared<CEvent1Consumer>(*ebf, "First"),
                make_shared<CEvent1Consumer>(*ebf, "Second"),
                make_shared<CDataEvent2Consumer>(*ebf),
                make_shared<CDataEvent3Consumer>(*ebf),
                make_shared<CEventExitConsumer>(*ebf)};
            (void)consumers;

            // Send CEvent1. Both 'First' and 'Second' consumers will receive
            // this event
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Send CEvent1 to everyone");
            ebf->SendEvent(CEvent1());

            // Send one more CEvent1 - for 'Second' consumer only. Specify it as
            // the argument for CEvent1 ctor
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                        "Send CEvent1 to 'Second' consumer only");
            ebf->SendEvent(CEvent1(
                dynamic_pointer_cast<const CEvent1Consumer>(consumers[1])
                    .get()));

            // Send data events
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Send CDataEvent2");
            ebf->SendEvent(CDataEvent2("Data2"));
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Send CDataEvent3");
            ebf->SendEvent(CDataEvent3({"Data3", 48}));

            // We completed; send CEventExit
            // We should not call IEBFramework::Exit() directly here immediately
            // because the events processing itself is being performed by
            // IEBFramework::Run() method in the dedicated thread.
            // Instead, we send CEventExit last to be sure the previous ones
            // have already been processed
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Send CEventExit");
            ebf->SendEvent(CEventExit());

            // Waiting for the dedicate thread complete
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
