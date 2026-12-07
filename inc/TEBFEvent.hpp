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

#include "IEBFEvent.hpp"

template <typename T>
class TEBFDataEvent : public IEBFEvent {
public:
    TEBFDataEvent(const std::string& aType, const T& aData)
        : IEBFEvent(aType), mData(aData) {}
    TEBFDataEvent(const std::string& aType, const T& aData,
                  const IEBFEventConsumer* aConsumer)
        : IEBFEvent(aType, aConsumer), mData(aData) {}
    virtual ~TEBFDataEvent() = default;

    TEBFDataEvent(const TEBFDataEvent&) = default;
    TEBFDataEvent(TEBFDataEvent&&) = default;
    TEBFDataEvent& operator=(const TEBFDataEvent&) = default;
    TEBFDataEvent& operator=(TEBFDataEvent&& aInstance) = default;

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
        virtual ~EVENT() = default;                                           \
                                                                              \
        EVENT(const EVENT&) = default;                                        \
        EVENT(EVENT&&) = default;                                             \
        EVENT& operator=(const EVENT&) = default;                             \
        EVENT& operator=(EVENT&&) = default;                                  \
                                                                              \
        std::shared_ptr<IEBFEvent> Clone() const override {                   \
            return std::make_shared<EVENT>(*this);                            \
        }                                                                     \
    };                                                                        \
                                                                              \
    class CONSUMER : public IEBFEventConsumer {                               \
    public:                                                                   \
        CONSUMER() : IEBFEventConsumer(#EVENT) {}                             \
        virtual ~CONSUMER() = default;                                        \
                                                                              \
        CONSUMER(const CONSUMER&) = default;                                  \
        CONSUMER(CONSUMER&&) = default;                                       \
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
                                                                              \
        void HandleEvent(const IEBFEvent& aEvent) final {                     \
            try {                                                             \
                if (!aEvent.Consumer() || aEvent.Consumer() == this) {        \
                    HandleEvent(dynamic_cast<const EVENT&>(aEvent));          \
                }                                                             \
            } catch (...) {}                                                  \
        }                                                                     \
        virtual void HandleEvent(const EVENT&) = 0;                           \
    };                                                                        \
                                                                              \
    inline EVENT::EVENT(const CONSUMER* aConsumer)                            \
        : IEBFEvent(#EVENT, aConsumer) {}

#define EBF_DECLARE_DATA_EVENT(EVENT, CONSUMER, DATA)                         \
    class CONSUMER;                                                           \
    class EVENT : public TEBFDataEvent<DATA> {                                \
    public:                                                                   \
        EVENT(const DATA& aData) : TEBFDataEvent<DATA>(#EVENT, aData) {}      \
        EVENT(const DATA& aData, const CONSUMER* aConsumer);                  \
        virtual ~EVENT() = default;                                           \
                                                                              \
        EVENT(const EVENT&) = default;                                        \
        EVENT(EVENT&&) = default;                                             \
        EVENT& operator=(const EVENT&) = default;                             \
        EVENT& operator=(EVENT&&) = default;                                  \
                                                                              \
        std::shared_ptr<IEBFEvent> Clone() const override {                   \
            return std::make_shared<EVENT>(*this);                            \
        }                                                                     \
    };                                                                        \
                                                                              \
    class CONSUMER : public IEBFEventConsumer {                               \
    public:                                                                   \
        CONSUMER() : IEBFEventConsumer(#EVENT) {}                             \
        virtual ~CONSUMER() = default;                                        \
                                                                              \
        CONSUMER(const CONSUMER&) = default;                                  \
        CONSUMER(CONSUMER&&) = default;                                       \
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
                                                                              \
        void HandleEvent(const IEBFEvent& aEvent) final {                     \
            try {                                                             \
                if (!aEvent.Consumer() || aEvent.Consumer() == this) {        \
                    HandleEvent(dynamic_cast<const EVENT&>(aEvent));          \
                }                                                             \
            } catch (...) {}                                                  \
        }                                                                     \
        virtual void HandleEvent(const EVENT&) = 0;                           \
    };                                                                        \
                                                                              \
    inline EVENT::EVENT(const DATA& aData, const CONSUMER* aConsumer)         \
        : TEBFDataEvent<DATA>(#EVENT, aData, aConsumer) {}

#endif /* TEBFEVENT_HPP_ */
