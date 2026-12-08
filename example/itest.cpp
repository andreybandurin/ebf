#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"

#include "itest.hpp"

ITest::ITest() {}

void MyConsumer::HandleEvent(const CEBFTimerExpiredEvent& aEvent) {
    mEBF.Logger().LogInfo("Timer %s::%s completed", aEvent.Type().c_str(),
                          aEvent.Name().c_str());
}
