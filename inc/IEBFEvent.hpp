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

class IEBFEventConsumer;

class IEBFEvent {
protected:
    IEBFEvent(const char* aType) : mType(aType) {}
    IEBFEvent(const char* aType, const IEBFEventConsumer* aConsumer)
        : mType(aType), mConsumer(aConsumer) {}
    virtual ~IEBFEvent() {}

public:
    IEBFEvent(const IEBFEvent&) = default;
    IEBFEvent(IEBFEvent&&) = default;
    IEBFEvent& operator=(const IEBFEvent& aInstance) {
        if (&aInstance != this) {
            mType = aInstance.mType;
            mConsumer = aInstance.mConsumer;
        }
        return *this;
    }
    IEBFEvent& operator=(IEBFEvent&& aInstance) {
        if (&aInstance != this) {
            mType = aInstance.mType;
            mConsumer = aInstance.mConsumer;
        }
        return *this;
    }

    virtual std::shared_ptr<IEBFEvent> Clone() const = 0;

    const std::string& Type() const { return mType; }
    const IEBFEventConsumer* Consumer() const { return mConsumer; }

protected:
    std::string mType;
    const IEBFEventConsumer* mConsumer = nullptr;
};

#endif /* IEBFEVENT_HPP_ */
