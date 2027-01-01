/******************************************************************************
 * TEBFasyncTaskEvent.hpp - Async task event template classes & macros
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

#ifndef TEBFASYNCTASKEVENT_H
#define TEBFASYNCTASKEVENT_H

#include <iostream>
#include <memory>
#include <stdexcept>
#include <typeinfo>
#include <utility>

#include "IEBFAsyncTaskEvent.hpp"

namespace ebf {

template <typename T>
class TEBFAsyncTaskDataEvent : public IEBFAsyncTaskEvent {
public:
    TEBFAsyncTaskDataEvent(const std::string& aType, const std::string& aName,
                           EEBFResult aResult, const T& aData)
        : IEBFAsyncTaskEvent(aType, aName, aResult), mData(aData) {}
    TEBFAsyncTaskDataEvent(const std::string& aType, const std::string& aName,
                           EEBFResult aResult, const T& aData,
                           const IEBFAsyncTaskEventConsumer* aConsumer)
        : IEBFAsyncTaskEvent(aType, aName, aResult, aConsumer), mData(aData) {}
    virtual ~TEBFAsyncTaskDataEvent() = default;

    TEBFAsyncTaskDataEvent(const TEBFAsyncTaskDataEvent&) = default;
    TEBFAsyncTaskDataEvent(TEBFAsyncTaskDataEvent&&) = default;
    TEBFAsyncTaskDataEvent& operator=(const TEBFAsyncTaskDataEvent&) = default;
    TEBFAsyncTaskDataEvent& operator=(TEBFAsyncTaskDataEvent&& aInstance) =
        default;

    T& Data() { return mData; }
    const T& Data() const { return mData; }

protected:
    T mData;
};

#define EBF_DECLARE_ASYNC_TASK_EVENT(EVENT, CONSUMER)                   \
    class CONSUMER;                                                     \
    class EVENT : public ebf::IEBFAsyncTaskEvent {                      \
    public:                                                             \
        EVENT(const std::string& aName, EEBFResult aResult)             \
            : ebf::IEBFAsyncTaskEvent(#EVENT, aName, aResult) {}        \
        EVENT(const std::string& aName, EEBFResult aResult,             \
              const CONSUMER* aConsumer);                               \
        virtual ~EVENT() = default;                                     \
                                                                        \
        EVENT(const EVENT&) = default;                                  \
        EVENT(EVENT&&) = default;                                       \
        EVENT& operator=(const EVENT&) = default;                       \
        EVENT& operator=(EVENT&&) = default;                            \
                                                                        \
        /* Preserve the concrete event type and derived payload when EBF \\
         * copies a completion notification into its event queue. */          \\
        std::shared_ptr<IEBFEvent> Clone() const override {             \
            return std::make_shared<EVENT>(*this);                      \
        }                                                               \
    };                                                                  \
                                                                        \
    class CONSUMER : public ebf::IEBFAsyncTaskEventConsumer {           \
    public:                                                             \
        CONSUMER(const std::string& aName)                              \
            : ebf::IEBFAsyncTaskEventConsumer(#EVENT, aName) {}         \
        virtual ~CONSUMER() = default;                                  \
                                                                        \
        CONSUMER(const CONSUMER&) = default;                            \
        CONSUMER(CONSUMER&&) = default;                                 \
        CONSUMER& operator=(const CONSUMER& aInstance) = default;       \
        CONSUMER& operator=(CONSUMER&& aInstance) = default;            \
                                                                        \
        using ebf::IEBFAsyncTaskEventConsumer::HandleEvent;             \
        void HandleEvent(const ebf::IEBFAsyncTaskEvent& aEvent) final { \
            try {                                                       \
                HandleEvent(dynamic_cast<const EVENT&>(aEvent));        \
            } catch (const std::bad_cast&) {}                           \
        }                                                               \
        virtual void HandleEvent(const EVENT&) = 0;                     \
    };                                                                  \
                                                                        \
    inline EVENT::EVENT(const std::string& aName, EEBFResult aResult,   \
                        const CONSUMER* aConsumer)                      \
        : ebf::IEBFAsyncTaskEvent(#EVENT, aName, aResult, aConsumer) {}

#define EBF_DECLARE_ASYNC_TASK_DATA_EVENT(EVENT, CONSUMER, DATA)               \
    class CONSUMER;                                                            \
    class EVENT : public ebf::TEBFAsyncTaskDataEvent<DATA> {                   \
    public:                                                                    \
        EVENT(const std::string& aName, EEBFResult aResult, const DATA& aData) \
            : ebf::TEBFAsyncTaskDataEvent<DATA>(#EVENT, aName, aResult,        \
                                                aData) {}                      \
        EVENT(const std::string& aName, EEBFResult aResult, const DATA& aData, \
              const CONSUMER* aConsumer);                                      \
        virtual ~EVENT() = default;                                            \
                                                                               \
        EVENT(const EVENT&) = default;                                         \
        EVENT(EVENT&&) = default;                                              \
        EVENT& operator=(const EVENT&) = default;                              \
        EVENT& operator=(EVENT&&) = default;                                   \
                                                                               \
        std::shared_ptr<IEBFEvent> Clone() const override {                    \
            return std::make_shared<EVENT>(*this);                             \
        }                                                                      \
    };                                                                         \
                                                                               \
    class CONSUMER : public ebf::IEBFAsyncTaskEventConsumer {                  \
    public:                                                                    \
        CONSUMER(const std::string& aName)                                     \
            : ebf::IEBFAsyncTaskEventConsumer(#EVENT, aName) {}                \
        virtual ~CONSUMER() = default;                                         \
                                                                               \
        CONSUMER(const CONSUMER&) = default;                                   \
        CONSUMER(CONSUMER&&) = default;                                        \
        CONSUMER& operator=(const CONSUMER& aInstance) = default;              \
        CONSUMER& operator=(CONSUMER&& aInstance) = default;                   \
                                                                               \
        void HandleEvent(const ebf::IEBFAsyncTaskEvent& aEvent) final {        \
            try {                                                              \
                HandleEvent(dynamic_cast<const EVENT&>(aEvent));               \
            } catch (const std::bad_cast&) {}                                  \
        }                                                                      \
        virtual void HandleEvent(const EVENT&) = 0;                            \
    };                                                                         \
                                                                               \
    inline EVENT::EVENT(const std::string& aName, EEBFResult aResult,          \
                        const DATA& aData, const CONSUMER* aConsumer)          \
        : ebf::TEBFAsyncTaskDataEvent<DATA>(#EVENT, aName, aResult, aData,     \
                                            aConsumer) {}

EBF_DECLARE_ASYNC_TASK_EVENT(CEBFAsyncTaskPendingEvent,
                             IEBFAsyncTaskPendingEventConsumer)
EBF_DECLARE_ASYNC_TASK_EVENT(CEBFAsyncTaskStartedEvent,
                             IEBFAsyncTaskStartedEventConsumer)
EBF_DECLARE_ASYNC_TASK_EVENT(CEBFAsyncTaskCompletedEvent,
                             IEBFAsyncTaskCompletedEventConsumer)

}  // namespace ebf

#endif /* TEBFASYNCTASKEVENT_H */
