#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"

#include "itest.hpp"

ITest::ITest() {}

MyConsumer::MyConsumer(IEBFramework& aEBF, const std::string& aName)
    : CEBFTimerExpiredEventConsumer(aName), mEBF(aEBF) {
    mEBF.SubscribeConsumer(this);
}

MyConsumer::~MyConsumer() {
    mEBF.UnsubscribeConsumer(this);
}

void MyConsumer::HandleEvent(const CEBFTimerExpiredEvent& aEvent) {
    mEBF.Logger().LogInfo("Example", "Timer %s completed",
                          aEvent.LogType().c_str());
}
