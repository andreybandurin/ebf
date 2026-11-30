/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#ifndef CEBFTIMER_HPP_
#define CEBFTIMER_HPP_

//#include <atomic>
#include <chrono>
//#include <condition_variable>
//#include <mutex>
//#include <thread>

#include "EBFGeneral.hpp"

class IEBFTimerEventConsumer;

class CEBFTimer {
public:
    CEBFTimer(uint32_t aTimeout, uint32_t aRepeat,
              IEBFTimerEventConsumer* aConsumer)
        : mConsumer(aConsumer),
          mTimeout(aTimeout),
          mRepeat(aRepeat),
          mEndTime(std::chrono::system_clock::now() +
                   std::chrono::milliseconds(aTimeout)) {}
    CEBFTimer() : mConsumer(NULL), mTimeout(0), mRepeat(0), mEndTime() {}
    virtual ~CEBFTimer() {}

    CEBFTimer(const CEBFTimer&) = default;
    CEBFTimer(CEBFTimer&&) = default;
    CEBFTimer& operator=(const CEBFTimer& aInstance) {
        if (&aInstance != this) {
            mConsumer = aInstance.mConsumer;
            mTimeout = aInstance.mTimeout;
            mRepeat = aInstance.mRepeat;
            mEndTime = aInstance.mEndTime;
        }

        return *this;
    }
    CEBFTimer& operator=(CEBFTimer&& aInstance) {
        if (&aInstance != this) {
            mConsumer = std::move(aInstance.mConsumer);
            mTimeout = std::move(aInstance.mTimeout);
            mRepeat = std::move(aInstance.mRepeat);
            mEndTime = std::move(aInstance.mEndTime);
        }

        return *this;
    }

    void Complete() {
        if (mRepeat > 0) {
            --mRepeat;
            mEndTime = std::chrono::system_clock::now() +
                       std::chrono::milliseconds(mTimeout);
        }
    }
    bool operator==(CEBFTimer const& aInstance) const {
        return (mConsumer == aInstance.mConsumer);
    }

    bool IsEmpty() const { return (NULL == mConsumer); }
    bool IsActive() const { return (mRepeat > 0); }

    IEBFTimerEventConsumer const* Consumer() const { return mConsumer; }
    uint32_t Timeout() const { return mTimeout; }
    uint32_t Repeat() const { return mRepeat; }
    std::chrono::time_point<std::chrono::system_clock> EndTime() const {
        return mEndTime;
    }
    std::chrono::milliseconds RemainingTime() const {
        auto now = std::chrono::system_clock::now();
        return (mEndTime > now)
                   ? std::chrono::duration_cast<std::chrono::milliseconds>(
                         mEndTime - now)
                   : std::chrono::milliseconds(0);
    }

protected:
    IEBFTimerEventConsumer* mConsumer;
    uint32_t mTimeout;
    uint32_t mRepeat;
    std::chrono::time_point<std::chrono::system_clock> mEndTime;
};

#endif /* CEBFTIMER_HPP_ */
