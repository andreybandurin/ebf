/*****************************************************************
 * Project        Event Based Framework
 * Author         Andrey Bandurin
 ****************************************************************/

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
