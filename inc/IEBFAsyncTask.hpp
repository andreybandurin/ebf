#ifndef IEBFASYNCTASK_H
#define IEBFASYNCTASK_H

#include <memory>
#include <string>

#include "EBFGeneral.hpp"

namespace ebf {

class IEBFramework;
class IEBFAsyncTaskEvent;

class EBF_EXPORT IEBFTask {
public:
    IEBFTask(const std::string& aName) : mName(aName) {}
    virtual ~IEBFTask() = default;

    IEBFTask(const IEBFTask&) = default;
    IEBFTask(IEBFTask&&) = default;
    IEBFTask& operator=(const IEBFTask&) = default;
    IEBFTask& operator=(IEBFTask&&) = default;

    const std::string& Name() const { return mName; }
    virtual std::string LogType() const { return mName; }

    virtual EEBFResult Exec(IEBFramework& aEBF) = 0;

protected:
    const std::string mName;
};

class EBF_EXPORT IEBFAsyncTask : public IEBFTask {
public:
    IEBFAsyncTask(const std::string& aName, EEBFTaskPriority aPriority,
                  uint32_t aWatchdogTimeoutMs)
        : IEBFTask(aName)
        , mPriority(aPriority)
        , mWatchdogTimeoutMs(aWatchdogTimeoutMs) {}
    virtual ~IEBFAsyncTask() = default;

    IEBFAsyncTask(const IEBFAsyncTask&) = default;
    IEBFAsyncTask(IEBFAsyncTask&&) = default;
    IEBFAsyncTask& operator=(const IEBFAsyncTask&) = default;
    IEBFAsyncTask& operator=(IEBFAsyncTask&&) = default;

    bool operator==(const IEBFAsyncTask& aInstance) const {
        return operator==(aInstance.Name());
    }
    bool operator==(const std::string& aName) const { return Name() == aName; }

    EEBFResult Exec(IEBFramework& aEBF) override = 0;
    virtual std::shared_ptr<IEBFAsyncTask> Clone() const = 0;

    virtual std::shared_ptr<IEBFAsyncTaskEvent> GetResult(
        EEBFResult aResult) const;

    EEBFTaskPriority Priority() const { return mPriority; }
    uint32_t Timeout() const { return mWatchdogTimeoutMs; }

protected:
    const EEBFTaskPriority mPriority = EEBFTaskPriNormal;
    const uint32_t mWatchdogTimeoutMs = EBF_NO_WATCHDOG;
};

}  // namespace ebf

#endif  // IEBFASYNCTASK_H
