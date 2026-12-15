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
#include "TEBFEvent.hpp"

class IEBFTimerEvent;
class IEBFTimerStartedEvent;
class IEBFTimerExpiredEvent;
class CEBFTimerStartedEvent;
class CEBFTimerExpiredEvent;

class IEBFTimerEventConsumer : public IEBFEventConsumer {
public:
    IEBFTimerEventConsumer(const std::string& aType, const std::string& aName)
        : IEBFEventConsumer(aType), mName(aName) {}
    virtual ~IEBFTimerEventConsumer() = default;

    IEBFTimerEventConsumer(const IEBFTimerEventConsumer&) = default;
    IEBFTimerEventConsumer(IEBFTimerEventConsumer&&) = default;
    IEBFTimerEventConsumer& operator=(const IEBFTimerEventConsumer&) = default;
    IEBFTimerEventConsumer& operator=(IEBFTimerEventConsumer&&) = default;

    void HandleEvent(const IEBFEvent& aEvent) final;
    virtual void HandleEvent(const IEBFTimerEvent&) = 0;

    const std::string LogType() const override {
        return mType + "(" + mName + ")";
    }
    std::string const& Name() const { return mName; }

protected:
    std::string mName;
};

class IEBFTimerEvent : public IEBFEvent {
public:
    IEBFTimerEvent(const std::string& aType, const std::string& aName)
        : IEBFEvent(aType), mName(aName) {}
    IEBFTimerEvent(const std::string& aType, const std::string& aName,
                   const IEBFTimerEventConsumer* aConsumer)
        : IEBFEvent(aType, aConsumer), mName(aName) {}
    virtual ~IEBFTimerEvent() = default;

    IEBFTimerEvent(const IEBFTimerEvent&) = default;
    IEBFTimerEvent(IEBFTimerEvent&&) = default;
    IEBFTimerEvent& operator=(const IEBFTimerEvent&) = default;
    IEBFTimerEvent& operator=(IEBFTimerEvent&&) = default;

    const std::string LogType() const override {
        return mType + "(" + mName + ")";
    }
    std::string const& Name() const { return mName; }

protected:
    std::string mName;
};

class IEBFTimerStartedEventConsumer : public IEBFTimerEventConsumer {
public:
    IEBFTimerStartedEventConsumer(const std::string& aType,
                                  const std::string& aName)
        : IEBFTimerEventConsumer(aType, aName) {}
    virtual ~IEBFTimerStartedEventConsumer() = default;

    IEBFTimerStartedEventConsumer(const IEBFTimerStartedEventConsumer&) =
        default;
    IEBFTimerStartedEventConsumer(IEBFTimerStartedEventConsumer&&) = default;
    IEBFTimerStartedEventConsumer& operator=(
        const IEBFTimerStartedEventConsumer&) = default;
    IEBFTimerStartedEventConsumer& operator=(IEBFTimerStartedEventConsumer&&) =
        default;

    void HandleEvent(const IEBFTimerEvent& aEvent) final;
    virtual void HandleEvent(const IEBFTimerStartedEvent&) = 0;
};

class IEBFTimerStartedEvent : public IEBFTimerEvent {
    // For derived types only
protected:
    IEBFTimerStartedEvent(const std::string& aType, const std::string& aName,
                          const std::chrono::system_clock::time_point& aEndTime)
        : IEBFTimerEvent(aType, aName), mEndTime(aEndTime) {}
    IEBFTimerStartedEvent(const std::string& aType, const std::string& aName,
                          const std::chrono::system_clock::time_point& aEndTime,
                          const IEBFTimerStartedEventConsumer* aConsumer)
        : IEBFTimerEvent(aType, aName, aConsumer), mEndTime(aEndTime) {}
    virtual ~IEBFTimerStartedEvent() = default;

    IEBFTimerStartedEvent(const IEBFTimerStartedEvent&) = default;
    IEBFTimerStartedEvent(IEBFTimerStartedEvent&&) = default;
    IEBFTimerStartedEvent& operator=(const IEBFTimerStartedEvent&) = default;
    IEBFTimerStartedEvent& operator=(IEBFTimerStartedEvent&&) = default;

public:
    const std::chrono::system_clock::time_point& EndTime() const {
        return mEndTime;
    }

protected:
    std::chrono::system_clock::time_point mEndTime;
};

class CEBFTimerStartedEventConsumer : public IEBFTimerStartedEventConsumer {
public:
    CEBFTimerStartedEventConsumer(const std::string& aName)
        : IEBFTimerStartedEventConsumer("CEBFTimerStartedEvent", aName) {}
    virtual ~CEBFTimerStartedEventConsumer() = default;

    CEBFTimerStartedEventConsumer(const CEBFTimerStartedEventConsumer&) =
        default;
    CEBFTimerStartedEventConsumer(CEBFTimerStartedEventConsumer&&) = default;
    CEBFTimerStartedEventConsumer& operator=(
        const CEBFTimerStartedEventConsumer&) = default;
    CEBFTimerStartedEventConsumer& operator=(CEBFTimerStartedEventConsumer&&) =
        default;

    void HandleEvent(const IEBFTimerStartedEvent& aEvent) final;
    virtual void HandleEvent(const CEBFTimerStartedEvent&) = 0;
};

class CEBFTimerStartedEvent : public IEBFTimerStartedEvent {
public:
    CEBFTimerStartedEvent(const std::string& aName,
                          const std::chrono::system_clock::time_point& aEndTime)
        : IEBFTimerStartedEvent("CEBFTimerStartedEvent", aName, aEndTime) {}
    CEBFTimerStartedEvent(const std::string& aName,
                          const std::chrono::system_clock::time_point& aEndTime,
                          const IEBFTimerStartedEventConsumer* aConsumer)
        : IEBFTimerStartedEvent("CEBFTimerStartedEvent", aName, aEndTime,
                                aConsumer) {}
    virtual ~CEBFTimerStartedEvent() = default;

    CEBFTimerStartedEvent(const CEBFTimerStartedEvent&) = default;
    CEBFTimerStartedEvent(CEBFTimerStartedEvent&&) = default;
    CEBFTimerStartedEvent& operator=(const CEBFTimerStartedEvent&) = default;
    CEBFTimerStartedEvent& operator=(CEBFTimerStartedEvent&&) = default;

    std::shared_ptr<IEBFEvent> Clone() const override {
        return std::make_shared<CEBFTimerStartedEvent>(*this);
    }
};

class IEBFTimerExpiredEventConsumer : public IEBFTimerEventConsumer {
public:
    IEBFTimerExpiredEventConsumer(const std::string& aType,
                                  const std::string& aName)
        : IEBFTimerEventConsumer(aType, aName) {}
    virtual ~IEBFTimerExpiredEventConsumer() = default;

    IEBFTimerExpiredEventConsumer(const IEBFTimerExpiredEventConsumer&) =
        default;
    IEBFTimerExpiredEventConsumer(IEBFTimerExpiredEventConsumer&&) = default;
    IEBFTimerExpiredEventConsumer& operator=(
        const IEBFTimerExpiredEventConsumer&) = default;
    IEBFTimerExpiredEventConsumer& operator=(IEBFTimerExpiredEventConsumer&&) =
        default;

    void HandleEvent(const IEBFTimerEvent& aEvent) final;
    virtual void HandleEvent(const IEBFTimerExpiredEvent&) = 0;
};

class IEBFTimerExpiredEvent : public IEBFTimerEvent {
    // For derived types only
protected:
    IEBFTimerExpiredEvent(const std::string& aType, const std::string& aName,
                          const std::chrono::system_clock::time_point& aEndTime)
        : IEBFTimerEvent(aType, aName), mEndTime(aEndTime) {}
    IEBFTimerExpiredEvent(const std::string& aType, const std::string& aName,
                          const std::chrono::system_clock::time_point& aEndTime,
                          const IEBFTimerExpiredEventConsumer* aConsumer)
        : IEBFTimerEvent(aType, aName, aConsumer), mEndTime(aEndTime) {}
    virtual ~IEBFTimerExpiredEvent() = default;

    IEBFTimerExpiredEvent(const IEBFTimerExpiredEvent&) = default;
    IEBFTimerExpiredEvent(IEBFTimerExpiredEvent&&) = default;
    IEBFTimerExpiredEvent& operator=(const IEBFTimerExpiredEvent&) = default;
    IEBFTimerExpiredEvent& operator=(IEBFTimerExpiredEvent&&) = default;

public:
    const std::chrono::system_clock::time_point& EndTime() const {
        return mEndTime;
    }

protected:
    std::chrono::system_clock::time_point mEndTime;
};

class CEBFTimerExpiredEventConsumer : public IEBFTimerExpiredEventConsumer {
public:
    CEBFTimerExpiredEventConsumer(const std::string& aName)
        : IEBFTimerExpiredEventConsumer("CEBFTimerExpiredEvent", aName) {}
    virtual ~CEBFTimerExpiredEventConsumer() = default;

    CEBFTimerExpiredEventConsumer(const CEBFTimerExpiredEventConsumer&) =
        default;
    CEBFTimerExpiredEventConsumer(CEBFTimerExpiredEventConsumer&&) = default;
    CEBFTimerExpiredEventConsumer& operator=(
        const CEBFTimerExpiredEventConsumer&) = default;
    CEBFTimerExpiredEventConsumer& operator=(CEBFTimerExpiredEventConsumer&&) =
        default;

    void HandleEvent(const IEBFTimerExpiredEvent& aEvent) final;
    virtual void HandleEvent(const CEBFTimerExpiredEvent&) = 0;
};

class CEBFTimerExpiredEvent : public IEBFTimerExpiredEvent {
public:
    CEBFTimerExpiredEvent(const std::string& aName,
                          const std::chrono::system_clock::time_point& aEndTime)
        : IEBFTimerExpiredEvent("CEBFTimerExpiredEvent", aName, aEndTime) {}
    CEBFTimerExpiredEvent(const std::string& aName,
                          const std::chrono::system_clock::time_point& aEndTime,
                          const IEBFTimerExpiredEventConsumer* aConsumer)
        : IEBFTimerExpiredEvent("CEBFTimerExpiredEvent", aName, aEndTime,
                                aConsumer) {}
    virtual ~CEBFTimerExpiredEvent() = default;

    CEBFTimerExpiredEvent(const CEBFTimerExpiredEvent&) = default;
    CEBFTimerExpiredEvent(CEBFTimerExpiredEvent&&) = default;
    CEBFTimerExpiredEvent& operator=(const CEBFTimerExpiredEvent&) = default;
    CEBFTimerExpiredEvent& operator=(CEBFTimerExpiredEvent&&) = default;

    std::shared_ptr<IEBFEvent> Clone() const override {
        return std::make_shared<CEBFTimerExpiredEvent>(*this);
    }
};

#endif  // IEBFTimerEvent_H
