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

template <typename T>
class TEBFTimerStartedDataEvent : public IEBFTimerStartedEvent {
public:
    TEBFTimerStartedDataEvent(
        const std::string& aType, const std::string& aName,
        const std::chrono::system_clock::time_point& aEndTime, const T& aData)
        : IEBFTimerStartedEvent(aType, aName, aEndTime), mData(aData) {}
    TEBFTimerStartedDataEvent(
        const std::string& aType, const std::string& aName,
        const std::chrono::system_clock::time_point& aEndTime, const T& aData,
        const IEBFTimerStartedEventConsumer* aConsumer)
        : IEBFTimerStartedEvent(aType, aName, aEndTime, aConsumer)
        , mData(aData) {}
    virtual ~TEBFTimerStartedDataEvent() = default;

    TEBFTimerStartedDataEvent(const TEBFTimerStartedDataEvent&) = default;
    TEBFTimerStartedDataEvent(TEBFTimerStartedDataEvent&&) = default;
    TEBFTimerStartedDataEvent& operator=(const TEBFTimerStartedDataEvent&) =
        default;
    TEBFTimerStartedDataEvent& operator=(TEBFTimerStartedDataEvent&&) = default;

    T& Data() { return mData; }
    T const& Data() const { return mData; }

protected:
    T mData;
};

template <typename T>
class TEBFTimerExpiredDataEvent : public IEBFTimerExpiredEvent {
public:
    TEBFTimerExpiredDataEvent(
        const std::string& aType, const std::string& aName,
        const std::chrono::system_clock::time_point& aEndTime, const T& aData)
        : IEBFTimerExpiredEvent(aType, aName, aEndTime), mData(aData) {}
    TEBFTimerExpiredDataEvent(
        const std::string& aType, const std::string& aName,
        const std::chrono::system_clock::time_point& aEndTime, const T& aData,
        const IEBFTimerExpiredEventConsumer* aConsumer)
        : IEBFTimerExpiredEvent(aType, aName, aEndTime, aConsumer)
        , mData(aData) {}
    virtual ~TEBFTimerExpiredDataEvent() = default;

    TEBFTimerExpiredDataEvent(const TEBFTimerExpiredDataEvent&) = default;
    TEBFTimerExpiredDataEvent(TEBFTimerExpiredDataEvent&&) = default;
    TEBFTimerExpiredDataEvent& operator=(const TEBFTimerExpiredDataEvent&) =
        default;
    TEBFTimerExpiredDataEvent& operator=(TEBFTimerExpiredDataEvent&&) = default;

    T& Data() { return mData; }
    T const& Data() const { return mData; }

protected:
    T mData;
};

#define EBF_DECLARE_TIMER_STARTED_EVENT(EVENT, CONSUMER)                       \
    class CONSUMER;                                                            \
    class EVENT : public IEBFTimerStartedEvent {                               \
    public:                                                                    \
        EVENT(const std::string& aName,                                        \
              const std::chrono::system_clock::time_point& aEndTime)           \
            : IEBFTimerStartedEvent(#EVENT, aName, aEndTime) {}                \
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
    class CONSUMER : public IEBFTimerStartedEventConsumer {                    \
    public:                                                                    \
        CONSUMER(const std::string& aName)                                     \
            : IEBFTimerStartedEventConsumer(#EVENT, aName) {}                  \
        virtual ~CONSUMER() {}                                                 \
                                                                               \
        CONSUMER(const CONSUMER& aInstance) = default;                         \
        CONSUMER(CONSUMER&& aInstance) = default;                              \
        CONSUMER& operator=(const CONSUMER&) = default;                        \
        CONSUMER& operator=(CONSUMER&&) = default;                             \
                                                                               \
        void HandleEvent(const IEBFTimerStartedEvent& aEvent) final {          \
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
        : IEBFTimerStartedEvent(#EVENT, aName, aEndTime, aConsumer) {}

#define EBF_DECLARE_DATA_TIMER_STARTED_EVENT(EVENT, CONSUMER, DATA)            \
    class CONSUMER;                                                            \
    class EVENT : public TEBFTimerStartedDataEvent<DATA> {                     \
    public:                                                                    \
        EVENT(const std::string& aName,                                        \
              const std::chrono::system_clock::time_point& aEndTime,           \
              const DATA& aData)                                               \
            : TEBFTimerStartedDataEvent<DATA>(#EVENT, aName, aEndTime,         \
                                              aData) {}                        \
        EVENT(const std::string& aName,                                        \
              const std::chrono::system_clock::time_point& aEndTime,           \
              const DATA& aData, const CONSUMER* aConsumer);                   \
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
    class CONSUMER : public IEBFTimerStartedEventConsumer {                    \
    public:                                                                    \
        CONSUMER(const std::string& aName)                                     \
            : IEBFTimerStartedEventConsumer(#EVENT, aName) {}                  \
        virtual ~CONSUMER() {}                                                 \
                                                                               \
        CONSUMER(const CONSUMER& aInstance) = default;                         \
        CONSUMER(CONSUMER&& aInstance) = default;                              \
        CONSUMER& operator=(const CONSUMER&) = default;                        \
        CONSUMER& operator=(CONSUMER&&) = default;                             \
                                                                               \
        void HandleEvent(const IEBFTimerStartedEvent& aEvent) final {          \
            try {                                                              \
                HandleEvent(dynamic_cast<const EVENT&>(aEvent));               \
            } catch (const std::bad_cast&) {}                                  \
        }                                                                      \
        virtual void HandleEvent(const EVENT&) = 0;                            \
    };                                                                         \
                                                                               \
    inline EVENT::EVENT(const std::string& aName,                              \
                        const std::chrono::system_clock::time_point& aEndTime, \
                        const DATA& aData, const CONSUMER* aConsumer)          \
        : TEBFTimerStartedDataEvent<DATA>(#EVENT, aName, aEndTime, aData,      \
                                          aConsumer) {}

#define EBF_DECLARE_TIMER_EXPIRED_EVENT(EVENT, CONSUMER)                       \
    class CONSUMER;                                                            \
    class EVENT : public IEBFTimerExpiredEvent {                               \
    public:                                                                    \
        EVENT(const std::string& aName,                                        \
              const std::chrono::system_clock::time_point& aEndTime)           \
            : IEBFTimerExpiredEvent(#EVENT, aName, aEndTime) {}                \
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
    class CONSUMER : public IEBFTimerExpiredEventConsumer {                    \
    public:                                                                    \
        CONSUMER(const std::string& aName)                                     \
            : IEBFTimerExpiredEventConsumer(#EVENT, aName) {}                  \
        virtual ~CONSUMER() {}                                                 \
                                                                               \
        CONSUMER(const CONSUMER& aInstance) = default;                         \
        CONSUMER(CONSUMER&& aInstance) = default;                              \
        CONSUMER& operator=(const CONSUMER&) = default;                        \
        CONSUMER& operator=(CONSUMER&&) = default;                             \
                                                                               \
        void HandleEvent(const IEBFTimerExpiredEvent& aEvent) final {          \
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
        : IEBFTimerExpiredEvent(#EVENT, aName, aEndTime, aConsumer) {}

#define EBF_DECLARE_DATA_TIMER_EXPIRED_EVENT(EVENT, CONSUMER, DATA)            \
    class CONSUMER;                                                            \
    class EVENT : public TEBFTimerExpiredDataEvent<DATA> {                     \
    public:                                                                    \
        EVENT(const std::string& aName,                                        \
              const std::chrono::system_clock::time_point& aEndTime,           \
              const DATA& aData)                                               \
            : TEBFTimerExpiredDataEvent<DATA>(#EVENT, aName, aEndTime,         \
                                              aData) {}                        \
        EVENT(const std::string& aName,                                        \
              const std::chrono::system_clock::time_point& aEndTime,           \
              const DATA& aData, const CONSUMER* aConsumer);                   \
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
    class CONSUMER : public IEBFTimerExpiredEventConsumer {                    \
    public:                                                                    \
        CONSUMER(const std::string& aName)                                     \
            : IEBFTimerExpiredEventConsumer(#EVENT, aName) {}                  \
        virtual ~CONSUMER() {}                                                 \
                                                                               \
        CONSUMER(const CONSUMER& aInstance) = default;                         \
        CONSUMER(CONSUMER&& aInstance) = default;                              \
        CONSUMER& operator=(const CONSUMER&) = default;                        \
        CONSUMER& operator=(CONSUMER&&) = default;                             \
                                                                               \
        void HandleEvent(const IEBFTimerExpiredEvent& aEvent) final {          \
            try {                                                              \
                HandleEvent(dynamic_cast<const EVENT&>(aEvent));               \
            } catch (const std::bad_cast&) {}                                  \
        }                                                                      \
        virtual void HandleEvent(const EVENT&) = 0;                            \
    };                                                                         \
                                                                               \
    inline EVENT::EVENT(const std::string& aName,                              \
                        const std::chrono::system_clock::time_point& aEndTime, \
                        const DATA& aData, const CONSUMER* aConsumer)          \
        : TEBFTimerExpiredDataEvent<DATA>(#EVENT, aName, aEndTime, aData,      \
                                          aConsumer) {}

#endif  // TEBFTIMEREVENT_H
