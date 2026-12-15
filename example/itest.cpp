#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"

#include "itest.hpp"

ITest::ITest() {}

CTimerConsumer::CTimerConsumer(IEBFramework& aEBF, const std::string& aName)
    : CEBFTimerExpiredEventConsumer(aName), mEBF(aEBF) {
    mEBF.SubscribeConsumer(this);
}

CTimerConsumer::~CTimerConsumer() {
    mEBF.UnsubscribeConsumer(this);
}

void CTimerConsumer::HandleEvent(const CEBFTimerExpiredEvent& aEvent) {
    mEBF.Logger().LogInfo("Example", "Timer %s completed",
                          aEvent.LogType().c_str());
}
