/******************************************************************************
 * TEBFTimerEvent.hpp - Timer events template classes & macros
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

#ifndef IEBFTimerEvent_H
#define IEBFTimerEvent_H

#include <chrono>
#include "IEBFEvent.hpp"

namespace ebf {

class IEBFTimerEvent;

class EBF_EXPORT IEBFTimerEventConsumer : public IEBFEventConsumer {
protected:
    IEBFTimerEventConsumer(const std::string& aType, const std::string& aName)
        : IEBFEventConsumer(aType), mName(aName) {}
    virtual ~IEBFTimerEventConsumer() = default;

    IEBFTimerEventConsumer(const IEBFTimerEventConsumer&) = default;
    IEBFTimerEventConsumer(IEBFTimerEventConsumer&&) = default;
    IEBFTimerEventConsumer& operator=(const IEBFTimerEventConsumer&) = default;
    IEBFTimerEventConsumer& operator=(IEBFTimerEventConsumer&&) = default;

public:
    void HandleEvent(const IEBFEvent& aEvent) final;
    virtual void HandleEvent(const IEBFTimerEvent&) = 0;

    const std::string LogType() const override {
        return mType + "(" + mName + ")";
    }
    std::string const& Name() const { return mName; }

protected:
    std::string mName;
};

class EBF_EXPORT IEBFTimerEvent : public IEBFEvent {
protected:
    IEBFTimerEvent(const std::string& aType, const std::string& aName,
                   const std::chrono::system_clock::time_point& aEndTime)
        : IEBFEvent(aType), mName(aName), mEndTime(aEndTime) {}
    IEBFTimerEvent(const std::string& aType, const std::string& aName,
                   const std::chrono::system_clock::time_point& aEndTime,
                   const IEBFTimerEventConsumer* aConsumer)
        : IEBFEvent(aType, aConsumer), mName(aName), mEndTime(aEndTime) {}
    virtual ~IEBFTimerEvent() = default;

    IEBFTimerEvent(const IEBFTimerEvent&) = default;
    IEBFTimerEvent(IEBFTimerEvent&&) = default;
    IEBFTimerEvent& operator=(const IEBFTimerEvent&) = default;
    IEBFTimerEvent& operator=(IEBFTimerEvent&&) = default;

public:
    const std::string LogType() const override {
        return mType + "(" + mName + ")";
    }
    std::string const& Name() const { return mName; }
    const std::chrono::system_clock::time_point& EndTime() const {
        return mEndTime;
    }

protected:
    const std::string mName;
    std::chrono::system_clock::time_point mEndTime;
};

inline void IEBFTimerEventConsumer::HandleEvent(const IEBFEvent& aEvent) {
    try {
        const auto& timerEvent = dynamic_cast<const IEBFTimerEvent&>(aEvent);

        // Empty name means the consumer handles all IEBFTimerEvent events
        if (timerEvent.Name() == Name() || Name() == "") {
            HandleEvent(timerEvent);
        }
    } catch (const std::bad_cast&) {}
}

}  // namespace ebf

#endif  // IEBFTimerEvent_H
