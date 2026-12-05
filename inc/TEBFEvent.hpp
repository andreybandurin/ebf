/******************************************************************************
 * TEBFEvent.hpp - Event template classes & macros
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

#ifndef TEBFEVENT_HPP_
#define TEBFEVENT_HPP_

#include <iostream>
#include <memory>
#include <stdexcept>
#include <utility>

#include "IEBFConsumer.hpp"
#include "IEBFEvent.hpp"

template <typename T>
class TEBFDataEvent : public IEBFEvent {
public:
    TEBFDataEvent(const char* aType, const T& aData)
        : IEBFEvent(aType), mData(aData) {}
    TEBFDataEvent(const char* aType, T&& aData)
        : IEBFEvent(aType), mData(std::move(aData)) {}
    TEBFDataEvent(const char* aType, const T& aData,
                  const IEBFEventConsumer* aConsumer)
        : IEBFEvent(aType, aConsumer), mData(aData) {}
    TEBFDataEvent(const char* aType, T&& aData,
                  const IEBFEventConsumer* aConsumer)
        : IEBFEvent(aType, aConsumer), mData(std::move(aData)) {}
    TEBFDataEvent(const TEBFDataEvent&) = default;
    TEBFDataEvent(TEBFDataEvent&&) = default;
    TEBFDataEvent& operator=(const TEBFDataEvent& aInstance) {
        if (&aInstance != this) {
            IEBFEvent::operator=(aInstance);
            mData = aInstance.mData;
        }
        return *this;
    }
    TEBFDataEvent& operator=(TEBFDataEvent&& aInstance) {
        if (&aInstance != this) {
            IEBFEvent::operator=(aInstance);
            mData = std::move(aInstance.mData);
        }
        return *this;
    }
    virtual ~TEBFDataEvent() {}

public:
    T& Data() { return mData; }
    T const& Data() const { return mData; }

protected:
    T mData;
};

#define EBF_DECLARE_EVENT(EVENT, CONSUMER)                                    \
    class CONSUMER;                                                           \
    class EVENT : public IEBFEvent {                                          \
    public:                                                                   \
        EVENT() : IEBFEvent(#EVENT) {}                                        \
        EVENT(const CONSUMER* aConsumer);                                     \
        EVENT(const EVENT&) = default;                                        \
        EVENT(EVENT&&) = default;                                             \
        EVENT& operator=(const EVENT& aInstance) {                            \
            if (&aInstance != this) {                                         \
                IEBFEvent::operator=(aInstance);                              \
            }                                                                 \
            return *this;                                                     \
        }                                                                     \
        EVENT& operator=(EVENT&& aInstance) {                                 \
            if (&aInstance != this) {                                         \
                IEBFEvent::operator=(std::move(aInstance));                   \
            }                                                                 \
            return *this;                                                     \
        }                                                                     \
        std::shared_ptr<IEBFEvent> Clone() const override {                   \
            return std::make_shared<EVENT>(*this);                            \
        }                                                                     \
    };                                                                        \
                                                                              \
    class CONSUMER : public IEBFEventConsumer {                               \
    public:                                                                   \
        CONSUMER() : mType(#EVENT) {}                                         \
        virtual ~CONSUMER() {}                                                \
        CONSUMER(const CONSUMER& aInstance) = default;                        \
        CONSUMER(CONSUMER&& aInstance) = default;                             \
        CONSUMER& operator=(const CONSUMER& aInstance) {                      \
            if (aInstance.Type() != Type()) {                                 \
                std::runtime_error(std::string("Types mismatch: ") + Type() + \
                                   " != " + aInstance.Type());                \
            }                                                                 \
            return *this;                                                     \
        }                                                                     \
        CONSUMER& operator=(CONSUMER&& aInstance) {                           \
            if (aInstance.Type() != Type()) {                                 \
                std::runtime_error(std::string("Types mismatch: ") + Type() + \
                                   " != " + aInstance.Type());                \
            }                                                                 \
            return *this;                                                     \
        }                                                                     \
        void HandleEvent(const IEBFEvent& aEvent) final {                     \
            try {                                                             \
                if (!aEvent.Consumer() || aEvent.Consumer() == this) {        \
                    HandleEvent(dynamic_cast<const EVENT&>(aEvent));          \
                }                                                             \
            } catch (...) {}                                                  \
        }                                                                     \
        virtual void HandleEvent(const EVENT&) = 0;                           \
        std::string const& Type() const override { return mType; }            \
                                                                              \
    private:                                                                  \
        const std::string mType;                                              \
    };                                                                        \
    inline EVENT::EVENT(const CONSUMER* aConsumer)                            \
        : IEBFEvent(#EVENT, aConsumer) {}

#define EBF_DECLARE_DATA_EVENT(EVENT, CONSUMER, DATA)                         \
    class CONSUMER;                                                           \
    class EVENT : public TEBFDataEvent<DATA> {                                \
    public:                                                                   \
        EVENT(const DATA& aData) : TEBFDataEvent<DATA>(#EVENT, aData) {}      \
        EVENT(const DATA& aData, const CONSUMER* aConsumer);                  \
                                                                              \
        EVENT(const EVENT&) = default;                                        \
        EVENT(EVENT&&) = default;                                             \
        EVENT& operator=(const EVENT& aInstance) {                            \
            if (&aInstance != this) {                                         \
                TEBFDataEvent<DATA>::operator=(aInstance);                    \
            }                                                                 \
            return *this;                                                     \
        }                                                                     \
        EVENT& operator=(EVENT&& aInstance) {                                 \
            if (&aInstance != this) {                                         \
                TEBFDataEvent<DATA>::operator=(std::move(aInstance));         \
            }                                                                 \
            return *this;                                                     \
        }                                                                     \
        std::shared_ptr<IEBFEvent> Clone() const override {                   \
            return std::make_shared<EVENT>(*this);                            \
        }                                                                     \
    };                                                                        \
                                                                              \
    class CONSUMER : public IEBFEventConsumer {                               \
    public:                                                                   \
        CONSUMER() : mType(#EVENT) {}                                         \
        virtual ~CONSUMER() {}                                                \
        CONSUMER(const CONSUMER& aInstance) = default;                        \
        CONSUMER(CONSUMER&& aInstance) = default;                             \
        CONSUMER& operator=(const CONSUMER& aInstance) {                      \
            if (aInstance.Type() != Type()) {                                 \
                std::runtime_error(std::string("Types mismatch: ") + Type() + \
                                   " != " + aInstance.Type());                \
            }                                                                 \
            return *this;                                                     \
        }                                                                     \
        CONSUMER& operator=(CONSUMER&& aInstance) {                           \
            if (aInstance.Type() != Type()) {                                 \
                std::runtime_error(std::string("Types mismatch: ") + Type() + \
                                   " != " + aInstance.Type());                \
            }                                                                 \
            return *this;                                                     \
        }                                                                     \
        void HandleEvent(const IEBFEvent& aEvent) final {                     \
            try {                                                             \
                if (!aEvent.Consumer() || aEvent.Consumer() == this) {        \
                    HandleEvent(dynamic_cast<const EVENT&>(aEvent));          \
                }                                                             \
            } catch (...) {}                                                  \
        }                                                                     \
        virtual void HandleEvent(const EVENT&) = 0;                           \
        std::string const& Type() const override { return mType; }            \
                                                                              \
    private:                                                                  \
        const std::string mType;                                              \
    };                                                                        \
    inline EVENT::EVENT(const DATA& aData, const CONSUMER* aConsumer)         \
        : TEBFDataEvent<DATA>(#EVENT, aData, aConsumer) {}

#define EBF_DECLARE_DATA_TIMER(TIMER_EXPIRED_EVENT, CONSUMER, NAME, DATA)      \
    class CONSUMER;                                                            \
    class TIMER_EXPIRED_EVENT : public TEBFTimerExpiredDataEvent<DATA> {       \
    public:                                                                    \
        TIMER_EXPIRED_EVENT(const std::string& aName, const DATA& aData)       \
            : TEBFTimerExpiredDataEvent<DATA>(aName, aData) {}                 \
        TIMER_EXPIRED_EVENT(const std::string& aName, const DATA& aData,       \
                            const CONSUMER* aConsumer);                        \
                                                                               \
        TIMER_EXPIRED_EVENT(const TIMER_EXPIRED_EVENT&) = default;             \
        TIMER_EXPIRED_EVENT(TIMER_EXPIRED_EVENT&&) = default;                  \
        TIMER_EXPIRED_EVENT& operator=(const TIMER_EXPIRED_EVENT& aInstance) { \
            if (&aInstance != this) {                                          \
                TEBFTimerExpiredDataEvent<DATA>::operator=(aInstance);         \
            }                                                                  \
            return *this;                                                      \
        }                                                                      \
        TIMER_EXPIRED_EVENT& operator=(TIMER_EXPIRED_EVENT&& aInstance) {      \
            if (&aInstance != this) {                                          \
                TEBFTimerExpiredDataEvent<DATA>::operator=(                    \
                    std::move(aInstance));                                     \
            }                                                                  \
            return *this;                                                      \
        }                                                                      \
        std::shared_ptr<IEBFEvent> Clone() const override {                    \
            return std::make_shared<TIMER_EXPIRED_EVENT>(*this);               \
        }                                                                      \
    };                                                                         \
                                                                               \
    class CONSUMER : public IEBFTimerExpiredEventConsumer {                    \
    public:                                                                    \
        CONSUMER() : IEBFTimerExpiredEventConsumer(#TIMER_EXPIRED_EVENT) {}    \
        virtual ~CONSUMER() {}                                                 \
        CONSUMER(const CONSUMER& aInstance) = default;                         \
        CONSUMER(CONSUMER&& aInstance) = default;                              \
        CONSUMER& operator=(const CONSUMER& aInstance) {                       \
            if (&aInstance != this) {                                          \
                IEBFTimerExpiredEventConsumer::operator=(*this);               \
            }                                                                  \
            return *this;                                                      \
        }                                                                      \
        CONSUMER& operator=(CONSUMER&& aInstance) {                            \
            if (&aInstance != this) {                                          \
                IEBFTimerExpiredEventConsumer::operator=(*this);               \
            }                                                                  \
            return *this;                                                      \
        }                                                                      \
        void HandleEvent(const IEBFEvent& aEvent) final {                      \
            try {                                                              \
                if (!aEvent.Consumer() || aEvent.Consumer() == this) {         \
                    HandleEvent(                                               \
                        dynamic_cast<const TIMER_EXPIRED_EVENT&>(aEvent));     \
                }                                                              \
            } catch (...) {}                                                   \
        }                                                                      \
        virtual void HandleEvent(const TIMER_EXPIRED_EVENT&) = 0;              \
        std::string const& Type() const override { return mType; }             \
                                                                               \
    private:                                                                   \
        const std::string mType;                                               \
    };                                                                         \
    inline TIMER_EXPIRED_EVENT::TIMER_EXPIRED_EVENT(const std::string& aName,  \
                                                    const DATA& aData,         \
                                                    const CONSUMER* aConsumer) \
        : TEBFTimerExpiredDataEvent<DATA>(aName, aData, aConsumer) {}

#endif /* TEBFEVENT_HPP_ */
