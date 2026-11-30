/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#ifndef TEBFEVENT_HPP_
#define TEBFEVENT_HPP_

#include <iostream>
#include <memory>
#include <stdexcept>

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

EBF_DECLARE_EVENT(CEBFTimerEvent, IEBFTimerEventConsumer)

#endif /* TEBFEVENT_HPP_ */
