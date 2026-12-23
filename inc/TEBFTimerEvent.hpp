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

#ifndef TEBFTIMEREVENT_H
#define TEBFTIMEREVENT_H

#include <typeinfo>

#include "IEBFTimerEvent.hpp"

namespace ebf {

#define EBF_DECLARE_TIMER_EVENT(EVENT, CONSUMER)                               \
    class CONSUMER;                                                            \
    class EVENT : public ebf::IEBFTimerEvent {                                 \
    public:                                                                    \
        EVENT(const std::string& aName,                                        \
              const std::chrono::system_clock::time_point& aEndTime)           \
            : ebf::IEBFTimerEvent(#EVENT, aName, aEndTime) {}                  \
        EVENT(const std::string& aName,                                        \
              const std::chrono::system_clock::time_point& aEndTime,           \
              const CONSUMER* aConsumer);                                      \
        virtual ~EVENT() = default;                                            \
                                                                               \
        EVENT(const EVENT&) = default;                                         \
        EVENT(EVENT&&) = default;                                              \
        EVENT& operator=(const EVENT& aInstance) = default;                    \
        EVENT& operator=(EVENT&& aInstance) = default;                         \
                                                                               \
        std::shared_ptr<IEBFEvent> Clone() const override {                    \
            return std::make_shared<EVENT>(*this);                             \
        }                                                                      \
    };                                                                         \
                                                                               \
    class CONSUMER : public ebf::IEBFTimerEventConsumer {                      \
    public:                                                                    \
        CONSUMER(const std::string& aName)                                     \
            : ebf::IEBFTimerEventConsumer(#EVENT, aName) {}                    \
        virtual ~CONSUMER() {}                                                 \
                                                                               \
        CONSUMER(const CONSUMER& aInstance) = default;                         \
        CONSUMER(CONSUMER&& aInstance) = default;                              \
        CONSUMER& operator=(const CONSUMER&) = default;                        \
        CONSUMER& operator=(CONSUMER&&) = default;                             \
                                                                               \
        using ebf::IEBFTimerEventConsumer::HandleEvent;                        \
        void HandleEvent(const ebf::IEBFTimerEvent& aEvent) final {            \
            try {                                                              \
                HandleEvent(dynamic_cast<const EVENT&>(aEvent));               \
            } catch (const std::bad_cast&) {}                                  \
        }                                                                      \
        virtual void HandleEvent(const EVENT&) = 0;                            \
    };                                                                         \
                                                                               \
    inline EVENT::EVENT(const std::string& aName,                              \
                        const std::chrono::system_clock::time_point& aEndTime, \
                        const CONSUMER* aConsumer)                             \
        : ebf::IEBFTimerEvent(#EVENT, aName, aEndTime, aConsumer) {}

EBF_DECLARE_TIMER_EVENT(CEBFTimerStartedEvent, IEBFTimerStartedEventConsumer)
EBF_DECLARE_TIMER_EVENT(CEBFTimerExpiredEvent, IEBFTimerExpiredEventConsumer)

}  // namespace ebf

#endif  // TEBFTIMEREVENT_H
