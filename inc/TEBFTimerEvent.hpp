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

#ifndef TEBFTIMEREVENT_HPP
#define TEBFTIMEREVENT_HPP

#include "TEBFEvent.hpp"

class IEBFTimerEvent;
class IEBFTimerExpiredEvent;

class IEBFTimerEventConsumer : public IEBFEventConsumer {
public:
    IEBFTimerEventConsumer(const char* aType, const char* aName)
        : IEBFEventConsumer(aType), mName(aName) {}
    virtual ~IEBFTimerEventConsumer() = default;

    IEBFTimerEventConsumer(const IEBFTimerEventConsumer&) = default;
    IEBFTimerEventConsumer(IEBFTimerEventConsumer&&) = default;
    IEBFTimerEventConsumer& operator=(const IEBFTimerEventConsumer&) = default;
    IEBFTimerEventConsumer& operator=(IEBFTimerEventConsumer&&) = default;

    void HandleEvent(const IEBFEvent& aEvent) final;
    virtual void HandleEvent(const IEBFTimerEvent&) = 0;

    std::string const& Name() const { return mName; }

protected:
    std::string mName;
};

class IEBFTimerEvent : public IEBFEvent {
public:
    IEBFTimerEvent(const char* aType, const std::string& aName)
        : IEBFEvent(aType), mName(aName) {}
    IEBFTimerEvent(const char* aType, const std::string& aName,
                   const IEBFTimerEventConsumer* aConsumer)
        : IEBFEvent(aType, aConsumer), mName(aName) {}
    virtual ~IEBFTimerEvent() = default;

    IEBFTimerEvent(const IEBFTimerEvent&) = default;
    IEBFTimerEvent(IEBFTimerEvent&&) = default;
    IEBFTimerEvent& operator=(const IEBFTimerEvent&) = default;
    IEBFTimerEvent& operator=(IEBFTimerEvent&&) = default;

    std::string const& Name() const { return mName; }

protected:
    std::string mName;
};

class IEBFTimerExpiredEventConsumer : public IEBFTimerEventConsumer {
public:
    IEBFTimerExpiredEventConsumer(const char* aType, const char* aName)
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
    IEBFTimerExpiredEvent(const char* aType, const std::string& aName)
        : IEBFTimerEvent(aType, aName) {}
    IEBFTimerExpiredEvent(const char* aType, const std::string& aName,
                          const IEBFTimerExpiredEventConsumer* aConsumer)
        : IEBFTimerEvent(aType, aName, aConsumer) {}
    virtual ~IEBFTimerExpiredEvent() = default;

    IEBFTimerExpiredEvent(const IEBFTimerExpiredEvent&) = default;
    IEBFTimerExpiredEvent(IEBFTimerExpiredEvent&&) = default;
    IEBFTimerExpiredEvent& operator=(const IEBFTimerExpiredEvent&) = default;
    IEBFTimerExpiredEvent& operator=(IEBFTimerExpiredEvent&&) = default;
};

template <typename T>
class TEBFTimerExpiredDataEvent : public IEBFTimerExpiredEvent {
public:
    TEBFTimerExpiredDataEvent(const char* aType, const std::string& aName,
                              const T& aData)
        : IEBFTimerExpiredEvent(aType, aName), mData(aData) {}
    TEBFTimerExpiredDataEvent(const char* aType, const std::string& aName,
                              const T& aData,
                              const IEBFTimerExpiredEventConsumer* aConsumer)
        : IEBFTimerExpiredEvent(aType, aName, aConsumer), mData(aData) {}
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

#define EBF_DECLARE_TIMER_EXPIRED_EVENT(EVENT, CONSUMER)                     \
    class CONSUMER;                                                          \
    class EVENT : public IEBFTimerExpiredEvent {                             \
    public:                                                                  \
        EVENT(const std::string& aName)                                      \
            : IEBFTimerExpiredEvent(#EVENT, aName) {}                        \
        EVENT(const std::string& aName, const CONSUMER* aConsumer);          \
        virtual ~EVENT() = default;                                          \
                                                                             \
        EVENT(const EVENT&) = default;                                       \
        EVENT(EVENT&&) = default;                                            \
        EVENT& operator=(const EVENT& aInstance) = default;                  \
        EVENT& operator=(EVENT&& aInstance) = default;                       \
                                                                             \
        std::shared_ptr<IEBFEvent> Clone() const override {                  \
            return std::make_shared<EVENT>(*this);                           \
        }                                                                    \
    };                                                                       \
                                                                             \
    class CONSUMER : public IEBFTimerExpiredEventConsumer {                  \
    public:                                                                  \
        CONSUMER(const char* aName)                                          \
            : IEBFTimerExpiredEventConsumer(#EVENT, aName) {}                \
        virtual ~CONSUMER() {}                                               \
                                                                             \
        CONSUMER(const CONSUMER& aInstance) = default;                       \
        CONSUMER(CONSUMER&& aInstance) = default;                            \
        CONSUMER& operator=(const CONSUMER&) = default;                      \
        CONSUMER& operator=(CONSUMER&&) = default;                           \
                                                                             \
        void HandleEvent(const IEBFTimerExpiredEvent& aEvent) final {        \
            try {                                                            \
                if (!aEvent.Consumer() || aEvent.Consumer() == this) {       \
                    HandleEvent(dynamic_cast<const EVENT&>(aEvent));         \
                }                                                            \
            } catch (...) {}                                                 \
        }                                                                    \
        virtual void HandleEvent(const EVENT&) = 0;                          \
    };                                                                       \
                                                                             \
    inline EVENT::EVENT(const std::string& aName, const CONSUMER* aConsumer) \
        : IEBFTimerExpiredEvent(#EVENT, aName, aConsumer) {}

#define EBF_DECLARE_DATA_TIMER_EXPIRED_EVENT(EVENT, CONSUMER, DATA)    \
    class CONSUMER;                                                    \
    class EVENT : public TEBFTimerExpiredDataEvent<DATA> {             \
    public:                                                            \
        EVENT(const std::string& aName, const DATA& aData)             \
            : TEBFTimerExpiredDataEvent<DATA>(#EVENT, aName, aData) {} \
        EVENT(const std::string& aName, const DATA& aData,             \
              const CONSUMER* aConsumer);                              \
        virtual ~EVENT() = default;                                    \
                                                                       \
        EVENT(const EVENT&) = default;                                 \
        EVENT(EVENT&&) = default;                                      \
        EVENT& operator=(const EVENT& aInstance) = default;            \
        EVENT& operator=(EVENT&& aInstance) = default;                 \
                                                                       \
        std::shared_ptr<IEBFEvent> Clone() const override {            \
            return std::make_shared<EVENT>(*this);                     \
        }                                                              \
    };                                                                 \
                                                                       \
    class CONSUMER : public IEBFTimerExpiredEventConsumer {            \
    public:                                                            \
        CONSUMER(const char* aName)                                    \
            : IEBFTimerExpiredEventConsumer(#EVENT, aName) {}          \
        virtual ~CONSUMER() {}                                         \
                                                                       \
        CONSUMER(const CONSUMER& aInstance) = default;                 \
        CONSUMER(CONSUMER&& aInstance) = default;                      \
        CONSUMER& operator=(const CONSUMER&) = default;                \
        CONSUMER& operator=(CONSUMER&&) = default;                     \
                                                                       \
        void HandleEvent(const IEBFTimerExpiredEvent& aEvent) final {  \
            try {                                                      \
                if (!aEvent.Consumer() || aEvent.Consumer() == this) { \
                    HandleEvent(dynamic_cast<const EVENT&>(aEvent));   \
                }                                                      \
            } catch (...) {}                                           \
        }                                                              \
        virtual void HandleEvent(const EVENT&) = 0;                    \
    };                                                                 \
                                                                       \
    inline EVENT::EVENT(const std::string& aName, const DATA& aData,   \
                        const CONSUMER* aConsumer)                     \
        : TEBFTimerExpiredDataEvent<DATA>(#EVENT, aName, aData, aConsumer) {}

EBF_DECLARE_TIMER_EXPIRED_EVENT(CEBFTimerExpiredEvent,
                                CEBFTimerExpiredEventConsumer)

#endif  // TEBFTIMEREVENT_HPP
