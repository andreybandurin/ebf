/******************************************************************************
 * IEBFEvent.hpp - Abstract event type definition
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

#ifndef IEBFEVENT_HPP_
#define IEBFEVENT_HPP_

#include <string>

#include "EBFGeneral.hpp"

namespace ebf {

class IEBFEvent;

class EBF_EXPORT IEBFEventConsumer {
protected:
    IEBFEventConsumer(const std::string& aType) : mType(aType) {}
    virtual ~IEBFEventConsumer() = default;

    IEBFEventConsumer(IEBFEventConsumer const&) = default;
    IEBFEventConsumer(IEBFEventConsumer&&) = default;
    IEBFEventConsumer& operator=(IEBFEventConsumer const&) = default;
    IEBFEventConsumer& operator=(IEBFEventConsumer&&) = default;

public:
    virtual void HandleEvent(const IEBFEvent&) = 0;

    const std::string& Type() const { return mType; }
    virtual const std::string LogType() const { return mType; }

protected:
    std::string mType;
};

class EBF_EXPORT IEBFEvent {
protected:
    IEBFEvent(const std::string& aType) : mType(aType) {}
    IEBFEvent(const std::string& aType, const IEBFEventConsumer* aConsumer)
        : mType(aType), mConsumer(aConsumer) {}
    virtual ~IEBFEvent() = default;

    IEBFEvent(const IEBFEvent&) = default;
    IEBFEvent(IEBFEvent&&) = default;
    IEBFEvent& operator=(const IEBFEvent&) = default;
    IEBFEvent& operator=(IEBFEvent&&) = default;

public:
    virtual std::shared_ptr<IEBFEvent> Clone() const = 0;

    const std::string& Type() const { return mType; }
    virtual const std::string LogType() const { return mType; }
    const IEBFEventConsumer* Consumer() const { return mConsumer; }

protected:
    const std::string mType;
    const IEBFEventConsumer* const mConsumer = nullptr;
};

}  // namespace ebf

#endif /* IEBFEVENT_HPP_ */
