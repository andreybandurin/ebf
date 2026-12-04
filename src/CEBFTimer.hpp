/*****************************************************************************
 * CEBFTimerMgr.cpp - EBF Timer class declaration
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://gnu.org>.
 *****************************************************************************/

#ifndef CEBFTIMER_HPP_
#define CEBFTIMER_HPP_

#include <chrono>
#include <string>

#include "EBFGeneral.hpp"

class IEBFTimerEventConsumer;

class CEBFTimer {
public:
    CEBFTimer(const char* aName, uint32_t aTimeoutMs, uint32_t aRepeat,
              IEBFTimerEventConsumer* aConsumer)
        : mName(aName),
          mConsumer(aConsumer),
          mTimeoutMs(aTimeoutMs),
          mRepeat(aRepeat),
          mEndTime(std::chrono::system_clock::now() +
                   std::chrono::milliseconds(aTimeoutMs)) {}
    //    CEBFTimer() : mConsumer(NULL), mTimeout(0), mRepeat(0), mEndTime() {}
    virtual ~CEBFTimer() {}

    CEBFTimer(const CEBFTimer&) = default;
    CEBFTimer(CEBFTimer&&) = default;
    CEBFTimer& operator=(const CEBFTimer& aInstance) {
        if (&aInstance != this) {
            mName = aInstance.mName;
            mConsumer = aInstance.mConsumer;
            mTimeoutMs = aInstance.mTimeoutMs;
            mRepeat = aInstance.mRepeat;
            mEndTime = aInstance.mEndTime;
        }

        return *this;
    }
    CEBFTimer& operator=(CEBFTimer&& aInstance) {
        if (&aInstance != this) {
            mName = std::move(aInstance.mName);
            mConsumer = std::move(aInstance.mConsumer);
            mTimeoutMs = std::move(aInstance.mTimeoutMs);
            mRepeat = std::move(aInstance.mRepeat);
            mEndTime = std::move(aInstance.mEndTime);
        }

        return *this;
    }

    void Complete() {
        if (mRepeat > 0) {
            --mRepeat;
            mEndTime = std::chrono::system_clock::now() +
                       std::chrono::milliseconds(mTimeoutMs);
        }
    }

    bool operator==(CEBFTimer const& aInstance) const {
        return mName == aInstance.mName && mConsumer == aInstance.mConsumer;
    }
    friend bool IsEqual(CEBFTimer const& aTimer, const std::string& aName,
                        const IEBFTimerEventConsumer* aConsumer) {
        return aTimer.mName == aName && aTimer.mConsumer == aConsumer;
    }

    bool IsActive() const { return (mRepeat > 0); }

    const std::string& Name() const { return mName; }
    IEBFTimerEventConsumer const* Consumer() const { return mConsumer; }
    uint32_t Timeout() const { return mTimeoutMs; }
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
    std::string mName;
    IEBFTimerEventConsumer* mConsumer;
    uint32_t mTimeoutMs;
    uint32_t mRepeat;
    std::chrono::time_point<std::chrono::system_clock> mEndTime;
};

#endif /* CEBFTIMER_HPP_ */
