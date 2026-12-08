#ifndef ITEST_HPP
#define ITEST_HPP

#include "IEBFTimerEvent.hpp"

class IEBFramework;

class ITest {
public:
    ITest();
};

class MyConsumer : public CEBFTimerExpiredEventConsumer {
public:
    MyConsumer(IEBFramework& aEBF, const std::string& aName)
        : CEBFTimerExpiredEventConsumer(aName), mEBF(aEBF) {}
    void HandleEvent(const CEBFTimerExpiredEvent& aEvent) override;

protected:
    IEBFramework& mEBF;
};

#endif  // ITEST_HPP
