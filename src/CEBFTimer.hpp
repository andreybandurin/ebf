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
    CEBFTimer(const std::string& aName, uint32_t aTimeoutMs, uint32_t aRepeat)
        : mName(aName)
        , mTimeoutMs(aTimeoutMs)
        , mRepeat(aRepeat)
        , mEndTime(std::chrono::steady_clock::now() +
                   std::chrono::milliseconds(aTimeoutMs)) {}
    virtual ~CEBFTimer() = default;

    CEBFTimer(const CEBFTimer&) = default;
    CEBFTimer(CEBFTimer&&) = default;
    CEBFTimer& operator=(const CEBFTimer& aInstance) = default;
    CEBFTimer& operator=(CEBFTimer&& aInstance) = default;

    void Complete() {
        if (mRepeat > 0) {
            --mRepeat;
            mEndTime = std::chrono::steady_clock::now() +
                       std::chrono::milliseconds(mTimeoutMs);
        }
    }

    bool operator==(const CEBFTimer& aInstance) const {
        return mName == aInstance.mName;
    }
    bool operator==(const std::string& aName) const { return mName == aName; }
    bool IsActive() const { return (mRepeat > 0); }

    const std::string& Name() const { return mName; }
    uint32_t Timeout() const { return mTimeoutMs; }
    uint32_t Repeat() const { return mRepeat; }
    std::chrono::time_point<std::chrono::steady_clock> EndTime() const {
        return mEndTime;
    }
    std::chrono::milliseconds RemainingTime() const {
        auto now = std::chrono::steady_clock::now();
        return (mEndTime > now)
                   ? std::chrono::duration_cast<std::chrono::milliseconds>(
                         mEndTime - now)
                   : std::chrono::milliseconds(0);
    }

protected:
    std::string mName;
    uint32_t mTimeoutMs = 0;
    uint32_t mRepeat = 0;
    std::chrono::time_point<std::chrono::steady_clock> mEndTime;
};

#endif /* CEBFTIMER_HPP_ */
