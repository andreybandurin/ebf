/******************************************************************************
 * TEBFTimerEvent.cpp - Timer events classes implemenation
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

#include <typeinfo>

#include "TEBFTimerEvent.hpp"

void IEBFTimerEventConsumer::HandleEvent(const IEBFEvent& aEvent) {
    try {
        const auto& timerEvent = dynamic_cast<const IEBFTimerEvent&>(aEvent);

        if (Name() == timerEvent.Name()) {
            HandleEvent(timerEvent);
        }
    } catch (const std::bad_cast&) {}
}

void IEBFTimerStartedEventConsumer::HandleEvent(const IEBFTimerEvent& aEvent) {
    try {
        HandleEvent(dynamic_cast<const IEBFTimerStartedEvent&>(aEvent));
    } catch (const std::bad_cast&) {}
}

void IEBFTimerExpiredEventConsumer::HandleEvent(const IEBFTimerEvent& aEvent) {
    try {
        HandleEvent(dynamic_cast<const IEBFTimerExpiredEvent&>(aEvent));
    } catch (const std::bad_cast&) {}
}

void CEBFTimerStartedEventConsumer::HandleEvent(
    const IEBFTimerStartedEvent& aEvent) {
    try {
        HandleEvent(dynamic_cast<const CEBFTimerStartedEvent&>(aEvent));
    } catch (const std::bad_cast&) {}
}

void CEBFTimerExpiredEventConsumer::HandleEvent(
    const IEBFTimerExpiredEvent& aEvent) {
    try {
        HandleEvent(dynamic_cast<const CEBFTimerExpiredEvent&>(aEvent));
    } catch (const std::bad_cast&) {}
}
