#ifndef IEBFASYNCTASKEVENT_H
#define IEBFASYNCTASKEVENT_H

#include <string>
#include <typeinfo>

#include "EBFGeneral.hpp"
#include "IEBFEvent.hpp"

namespace ebf {

class IEBFTaskEvent;
class IEBFAsyncTaskEvent;

class EBF_EXPORT IEBFTaskEventConsumer : public IEBFEventConsumer {
protected:
    IEBFTaskEventConsumer(const std::string& aType, const std::string& aName)
        : IEBFEventConsumer(aType), mName(aName) {}
    virtual ~IEBFTaskEventConsumer() = default;

    IEBFTaskEventConsumer(IEBFTaskEventConsumer const&) = default;
    IEBFTaskEventConsumer(IEBFTaskEventConsumer&&) = default;
    IEBFTaskEventConsumer& operator=(IEBFTaskEventConsumer const&) = default;
    IEBFTaskEventConsumer& operator=(IEBFTaskEventConsumer&&) = default;

public:
    void HandleEvent(const IEBFEvent& aEvent) final;
    virtual void HandleEvent(const IEBFTaskEvent&) = 0;

    const std::string LogType() const override {
        return mType + "(" + mName + ")";
    }
    std::string const& Name() const { return mName; }

protected:
    std::string mName;
};

class EBF_EXPORT IEBFTaskEvent : public IEBFEvent {
protected:
    IEBFTaskEvent(const std::string& aType, const std::string& aName)
        : IEBFEvent(aType), mName(aName) {}
    IEBFTaskEvent(const std::string& aType, const std::string& aName,
                  const IEBFTaskEventConsumer* aConsumer)
        : IEBFEvent(aType, aConsumer), mName(aName) {}
    virtual ~IEBFTaskEvent() = default;

    IEBFTaskEvent(const IEBFTaskEvent&) = default;
    IEBFTaskEvent(IEBFTaskEvent&&) = default;
    IEBFTaskEvent& operator=(const IEBFTaskEvent&) = default;
    IEBFTaskEvent& operator=(IEBFTaskEvent&&) = default;

public:
    const std::string LogType() const override {
        return mType + "(" + mName + ")";
    }
    std::string const& Name() const { return mName; }

protected:
    std::string mName;
};

inline void IEBFTaskEventConsumer::HandleEvent(const IEBFEvent& aEvent) {
    try {
        const auto& taskEvent = dynamic_cast<const IEBFTaskEvent&>(aEvent);

        // Empty name means the consumer handles all IEBFTaskEvent events
        if (taskEvent.Name() == Name() || Name() == "") {
            HandleEvent(taskEvent);
        }
    } catch (const std::bad_cast&) {}
}

class EBF_EXPORT IEBFAsyncTaskEventConsumer : public IEBFTaskEventConsumer {
protected:
    IEBFAsyncTaskEventConsumer(const std::string& aType,
                               const std::string& aName)
        : IEBFTaskEventConsumer(aType, aName) {}
    virtual ~IEBFAsyncTaskEventConsumer() = default;

    IEBFAsyncTaskEventConsumer(IEBFAsyncTaskEventConsumer const&) = default;
    IEBFAsyncTaskEventConsumer(IEBFAsyncTaskEventConsumer&&) = default;
    IEBFAsyncTaskEventConsumer& operator=(IEBFAsyncTaskEventConsumer const&) =
        default;
    IEBFAsyncTaskEventConsumer& operator=(IEBFAsyncTaskEventConsumer&&) =
        default;

public:
    using IEBFTaskEventConsumer::HandleEvent;
    void HandleEvent(const IEBFTaskEvent& aEvent) final;
    virtual void HandleEvent(const IEBFAsyncTaskEvent&) = 0;
};

class EBF_EXPORT IEBFAsyncTaskEvent : public IEBFTaskEvent {
protected:
    IEBFAsyncTaskEvent(const std::string& aType, const std::string& aName,
                       EEBFResult aResult)
        : IEBFTaskEvent(aType, aName), mResult(aResult) {}
    IEBFAsyncTaskEvent(const std::string& aType, const std::string& aName,
                       EEBFResult aResult,
                       const IEBFAsyncTaskEventConsumer* aConsumer)
        : IEBFTaskEvent(aType, aName, aConsumer), mResult(aResult) {}
    virtual ~IEBFAsyncTaskEvent() = default;

    IEBFAsyncTaskEvent(const IEBFAsyncTaskEvent&) = default;
    IEBFAsyncTaskEvent(IEBFAsyncTaskEvent&&) = default;
    IEBFAsyncTaskEvent& operator=(const IEBFAsyncTaskEvent&) = default;
    IEBFAsyncTaskEvent& operator=(IEBFAsyncTaskEvent&&) = default;

public:
    EEBFResult Result() const { return mResult; }

protected:
    EEBFResult mResult;
};

inline void IEBFAsyncTaskEventConsumer::HandleEvent(
    const IEBFTaskEvent& aEvent) {
    try {
        HandleEvent(dynamic_cast<const IEBFAsyncTaskEvent&>(aEvent));
    } catch (const std::bad_cast&) {}
}

}  // namespace ebf

#endif  // IEBFASYNCTASKEVENT_H
