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

#ifndef IEBFTIMEREVENT_H
#define IEBFTIMEREVENT_H

#include "TEBFEvent.hpp"

class IEBFTimerEvent;
class IEBFTimerExpiredEvent;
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
    IEBFTimerExpiredEvent(const std::string& aType, const std::string& aName)
        : IEBFTimerEvent(aType, aName) {}
    IEBFTimerExpiredEvent(const std::string& aType, const std::string& aName,
                          const IEBFTimerExpiredEventConsumer* aConsumer)
        : IEBFTimerEvent(aType, aName, aConsumer) {}
    virtual ~IEBFTimerExpiredEvent() = default;

    IEBFTimerExpiredEvent(const IEBFTimerExpiredEvent&) = default;
    IEBFTimerExpiredEvent(IEBFTimerExpiredEvent&&) = default;
    IEBFTimerExpiredEvent& operator=(const IEBFTimerExpiredEvent&) = default;
    IEBFTimerExpiredEvent& operator=(IEBFTimerExpiredEvent&&) = default;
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
    CEBFTimerExpiredEvent(const std::string& aName)
        : IEBFTimerExpiredEvent("CEBFTimerExpiredEvent", aName) {}
    CEBFTimerExpiredEvent(const std::string& aName,
                          const IEBFTimerExpiredEventConsumer* aConsumer)
        : IEBFTimerExpiredEvent("CEBFTimerExpiredEvent", aName, aConsumer) {}
    virtual ~CEBFTimerExpiredEvent() = default;

    CEBFTimerExpiredEvent(const CEBFTimerExpiredEvent&) = default;
    CEBFTimerExpiredEvent(CEBFTimerExpiredEvent&&) = default;
    CEBFTimerExpiredEvent& operator=(const CEBFTimerExpiredEvent&) = default;
    CEBFTimerExpiredEvent& operator=(CEBFTimerExpiredEvent&&) = default;

    std::shared_ptr<IEBFEvent> Clone() const override {
        return std::make_shared<CEBFTimerExpiredEvent>(*this);
    }
};

#endif  // IEBFTIMEREVENT_H
