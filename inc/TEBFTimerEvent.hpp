#ifndef TEBFTIMEREVENT_HPP
#define TEBFTIMEREVENT_HPP

#include "IEBFConsumer.hpp"
#include "TEBFEvent.hpp"

class IEBFTimerEvent;
class IEBFTimerEventConsumer : public IEBFEventConsumer {
public:
    IEBFTimerEventConsumer() = default;
    virtual ~IEBFTimerEventConsumer() = default;

    IEBFTimerEventConsumer(IEBFTimerEventConsumer const&) = default;
    IEBFTimerEventConsumer(IEBFTimerEventConsumer&&) = default;
    IEBFTimerEventConsumer& operator=(IEBFTimerEventConsumer const&) = default;
    IEBFTimerEventConsumer& operator=(IEBFTimerEventConsumer&&) = default;

    void HandleEvent(const IEBFEvent& aEvent) final {
        try {
            if (!aEvent.Consumer() || aEvent.Consumer() == this) {
                HandleEvent(dynamic_cast<const IEBFTimerEvent&>(aEvent));
            }
        } catch (...) {}
    }
    virtual void HandleEvent(const IEBFTimerEvent&) = 0;
    virtual const std::string& Name() const = 0;
};

class IEBFTimerEvent : public IEBFEvent {
public:
    IEBFTimerEvent(const char* aType, const std::string& aName)
        : IEBFEvent(aType), mName(aName) {}
    IEBFTimerEvent(const char* aType, const std::string& aName,
                   const IEBFEventConsumer* aConsumer)
        : IEBFEvent(aType, aConsumer), mName(aName) {}
    IEBFTimerEvent(const IEBFTimerEvent&) = default;
    IEBFTimerEvent(IEBFTimerEvent&&) = default;
    IEBFTimerEvent& operator=(const IEBFTimerEvent& aInstance) {
        if (&aInstance != this) {
            IEBFEvent::operator=(aInstance);
            mName = aInstance.mName;
        }
        return *this;
    }
    IEBFTimerEvent& operator=(IEBFTimerEvent&& aInstance) {
        if (&aInstance != this) {
            IEBFEvent::operator=(aInstance);
            mName = std::move(aInstance.mName);
        }
        return *this;
    }
    virtual ~CEBFTimerExpiredEvent() = default;

public:
    std::string const& Name() const { return mName; }

protected:
    std::string mName;
};

class CEBFTimerExpiredEvent : public IEBFEvent {
public:
    CEBFTimerExpiredEvent(const char* aType, const std::string& aName)
        : IEBFEvent(aType), mName(aName) {}
    CEBFTimerExpiredEvent(const char* aType, const std::string& aName,
                          const IEBFTimerEventConsumer* aConsumer)
        : IEBFTimerEvent(aType, aConsumer), mName(aName) {}
    CEBFTimerExpiredEvent(const CEBFTimerExpiredEvent&) = default;
    CEBFTimerExpiredEvent(CEBFTimerExpiredEvent&&) = default;
    CEBFTimerExpiredEvent& operator=(const CEBFTimerExpiredEvent& aInstance) {
        if (&aInstance != this) {
            IEBFEvent::operator=(aInstance);
            mName = aInstance.mName;
        }
        return *this;
    }
    CEBFTimerExpiredEvent& operator=(CEBFTimerExpiredEvent&& aInstance) {
        if (&aInstance != this) {
            IEBFEvent::operator=(aInstance);
            mName = std::move(aInstance.mName);
        }
        return *this;
    }
    virtual ~CEBFTimerExpiredEvent() {}

public:
    std::string const& Name() const { return mName; }

protected:
    std::string mName;
};

class IEBFTimerEventConsumer : public IEBFEventConsumer {
protected:
    IEBFTimerEventConsumer(const char* aType) : mType(aType) {}

public:
    IEBFTimerEventConsumer() : mType("CEBFTimerExpiredEvent") {}
    virtual ~IEBFTimerEventConsumer() {}
    IEBFTimerEventConsumer(const IEBFTimerEventConsumer&) = default;
    IEBFTimerEventConsumer(IEBFTimerEventConsumer&&) = default;
    IEBFTimerEventConsumer& operator=(const IEBFTimerEventConsumer& aInstance) {
        if (&aInstance != this) {
            IEBFEventConsumer::operator=(*this);
        }
        return *this;
    }
    IEBFTimerEventConsumer& operator=(IEBFTimerEventConsumer&& aInstance) {
        if (&aInstance != this) {
            IEBFEventConsumer::operator=(*this);
        }
        return *this;
    }
    void HandleEvent(const IEBFEvent& aEvent) final {
        try {
            if (!aEvent.Consumer() || aEvent.Consumer() == this) {
                HandleEvent(
                    dynamic_cast<const IEBFTimerEventConsumer&>(aEvent));
            }
        } catch (...) {}
    }
    virtual void HandleEvent(const IEBFTimerEvent&) = 0;
    std::string const& Type() const override { return mType; }

private:
    const std::string mType;
};

class IEBFTimerExpiredEventConsumer : public IEBFEventConsumer {
protected:
    IEBFTimerExpiredEventConsumer(const char* aType) : mType(aType) {}

public:
    IEBFTimerExpiredEventConsumer() : mType("CEBFTimerExpiredEvent") {}
    virtual ~IEBFTimerExpiredEventConsumer() {}
    IEBFTimerExpiredEventConsumer(const IEBFTimerExpiredEventConsumer&) =
        default;
    IEBFTimerExpiredEventConsumer(IEBFTimerExpiredEventConsumer&&) = default;
    IEBFTimerExpiredEventConsumer& operator=(
        const IEBFTimerExpiredEventConsumer& aInstance) {
        if (&aInstance != this) {
            IEBFEventConsumer::operator=(*this);
        }
        return *this;
    }
    IEBFTimerExpiredEventConsumer& operator=(
        IEBFTimerExpiredEventConsumer&& aInstance) {
        if (&aInstance != this) {
            IEBFEventConsumer::operator=(*this);
        }
        return *this;
    }
    void HandleEvent(const IEBFEvent& aEvent) final {
        try {
            if (!aEvent.Consumer() || aEvent.Consumer() == this) {
                HandleEvent(dynamic_cast<const CEBFTimerExpiredEvent&>(aEvent));
            }
        } catch (...) {}
    }
    virtual void HandleEvent(const CEBFTimerExpiredEvent&) = 0;
    std::string const& Type() const override { return mType; }

private:
    const std::string mType;
};

template <typename T>
class TEBFTimerExpiredDataEvent : public CEBFTimerExpiredEvent {
public:
    TEBFTimerExpiredDataEvent(const char* aType, const std::string& aName,
                              const T& aData)
        : CEBFTimerExpiredEvent(aType, aName), mData(aData) {}
    TEBFTimerExpiredDataEvent(const char* aType, const std::string& aName,
                              const T& aData,
                              const IEBFTimerExpiredEventConsumer* aConsumer)
        : CEBFTimerExpiredEvent(aType, aConsumer, aName), mData(aData) {}
    TEBFTimerExpiredDataEvent(const TEBFTimerExpiredDataEvent&) = default;
    TEBFTimerExpiredDataEvent(TEBFTimerExpiredDataEvent&&) = default;
    TEBFTimerExpiredDataEvent& operator=(
        const TEBFTimerExpiredDataEvent& aInstance) {
        if (&aInstance != this) {
            CEBFTimerExpiredEvent::operator=(aInstance);
            mData = aInstance.mData;
        }
        return *this;
    }
    TEBFTimerExpiredDataEvent& operator=(
        TEBFTimerExpiredDataEvent&& aInstance) {
        if (&aInstance != this) {
            CEBFTimerExpiredEvent::operator=(aInstance);
            mData = std::move(aInstance.mData);
        }
        return *this;
    }
    virtual ~TEBFTimerExpiredDataEvent() {}

public:
    T& Data() { return mData; }
    T const& Data() const { return mData; }

protected:
    T mData;
};

#endif  // TEBFTIMEREVENT_HPP
