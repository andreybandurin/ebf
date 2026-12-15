#ifndef ITEST_HPP
#define ITEST_HPP

#include "IEBFTimerEvent.hpp"

class IEBFramework;

class ITest {
public:
    ITest();
};

class CTimerConsumer : public CEBFTimerExpiredEventConsumer {
public:
    CTimerConsumer(IEBFramework& aEBF, const std::string& aName);
    virtual ~CTimerConsumer();

    void HandleEvent(const CEBFTimerExpiredEvent& aEvent) override;

protected:
    IEBFramework& mEBF;
};

#endif  // ITEST_HPP
