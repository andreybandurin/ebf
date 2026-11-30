/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#ifndef CEBFRAMEWORK_HPP_
#define CEBFRAMEWORK_HPP_

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>

#include "IEBFramework.hpp"

class CEBFEventProcessor;
class CEBFWatchdog;
class CEBFTimerMgr;
class CEBFServiceEventConsumer;
enum EEBFServiceCommand : unsigned;

class CEBFramework : public IEBFramework {
public:
    CEBFramework(uint32_t aMainloopTimeoutMs, uint32_t aWatchdogTimeoutMs,
                 EEBFLogSeverity aDefaultSeverity);
    virtual ~CEBFramework();

    EEBFResult Run() override;
    EEBFResult Pause() override;
    EEBFResult Resume() override;
    EEBFResult Abort() override;
    EEBFResult Exit() override;

    /*
     * Loggers management
     */
    const IEBFLogger& Logger() const override { return *mLogger; }

    /*
     * Events
     */
    void SendEvent(const IEBFEvent& aEvent) override;

    EEBFResult StartTimer(uint32_t aTimeout, uint32_t aRepeat,
                          IEBFTimerEventConsumer* aConsumer) override;
    EEBFResult StopTimer(IEBFTimerEventConsumer* aConsumer) override;

protected:
    EEBFResult init() override;
    void SendEvent(EEBFServiceCommand command);

    enum EFWState {
        EFWStateIdle = 0,
        EFWStateRunnng,
        EFWStatePaused,
        EFWStateClosed,
        EFWStateMax
    };

protected:
    std::atomic<EFWState> mState;
    static const char* StrEFWState[];

    std::shared_ptr<CEBFEventProcessor> mEventProcessor;
    std::shared_ptr<CEBFServiceEventConsumer> mServiceEventConsumer;

    EEBFLogSeverity mDefaultSeverity;
    std::shared_ptr<IEBFLogger> mLogger;
    std::shared_ptr<CEBFWatchdog> mWatchdog;

    std::shared_ptr<CEBFTimerMgr> mTimerMgr;
    std::mutex mEventMtx;
    std::condition_variable mEventCvr;
};

#endif /* CEBFRAMEWORK_HPP_ */
