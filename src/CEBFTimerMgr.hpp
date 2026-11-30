/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#ifndef EBF_SRC_CEBFTIMERMGR_HPP_
#define EBF_SRC_CEBFTIMERMGR_HPP_

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <vector>

#include "EBFGeneral.hpp"

#include "CEBFTimer.hpp"

class IEBFramework;
class IEBFTimerEventConsumer;

class CEBFTimerMgr {
public:
    explicit CEBFTimerMgr(IEBFramework& aParent);
    virtual ~CEBFTimerMgr();

    EEBFResult Init();
    EEBFResult StartTimer(uint32_t aTimeout, uint32_t aRepeat,
                          IEBFTimerEventConsumer* aConsumer);
    EEBFResult StopTimer(IEBFTimerEventConsumer* aConsumer);

protected:
    CEBFTimerMgr(CEBFTimerMgr const&);
    CEBFTimerMgr& operator=(CEBFTimerMgr const&) = delete;

    enum ETMState {
        ETMStateNotInitialized = 0,
        ETMStateIdle,
        ETMStateChecking,
        ETMStateActive,
        ETMStateClosing,
        ETMStateMax
    };

    static void exec(CEBFTimerMgr* aThis);

    void checkAndStartIfAny();
    void checkAndSendEvent();

protected:
    IEBFramework& mEBF;
    std::atomic<ETMState> mState;
    static char const* StrETMState[];
    std::vector<CEBFTimer> mTimerVector;
    std::thread* mThread;
    std::mutex mVectorMutex;
    std::mutex mMutex;
    std::condition_variable mCondVar;
};

#endif /* EBF_SRC_CEBFTIMERMGR_HPP_ */
