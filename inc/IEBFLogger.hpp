
#ifndef IEBFLOGGER_HPP_
#define IEBFLOGGER_HPP_

#include <istream>

#include "EBFGeneral.hpp"

class IEBFLogChannel {
public:
    IEBFLogChannel(EEBFLogChannel aType) : mType(aType) {}
    IEBFLogChannel(const IEBFLogChannel&) = delete;
    IEBFLogChannel(IEBFLogChannel&&) = delete;
    virtual ~IEBFLogChannel() {}

    IEBFLogChannel& operator=(const IEBFLogChannel&) = delete;
    IEBFLogChannel& operator=(IEBFLogChannel&&) = delete;

    virtual EEBFResult Init() {
        mReady = true;
        return EEBFResOk;
    }
    virtual EEBFResult out(const char* aStr) const = 0;

    virtual bool operator==(const IEBFLogChannel& aInstance) const { return mType == aInstance.mType; }
    bool IsReady() const { return mReady; }
    EEBFLogChannel Type() const { return mType; }

protected:
    const EEBFLogChannel mType;
    bool mReady = false;
};

class IEBFLogger {
public:
    IEBFLogger() {}
    IEBFLogger(const IEBFLogger&) = delete;
    IEBFLogger(IEBFLogger&&) = delete;
    virtual ~IEBFLogger() {}

    IEBFLogger& operator=(const IEBFLogger&) = delete;
    IEBFLogger& operator=(IEBFLogger&&) = delete;

    virtual EEBFResult Init() = 0;

    virtual EEBFResult AddLogChannel(EEBFLogChannel aType) = 0;
    virtual EEBFResult AddLogChannel(EEBFLogChannel Type,
                                     const char* aFilePathname) = 0;
    virtual EEBFResult AddLogChannel(EEBFLogChannel Type,
                                     const char* aFilePathname,
                                     char aSeparator) = 0;
    virtual EEBFResult AddLogChannel(std::shared_ptr<IEBFLogChannel> aChannel) = 0;
    virtual EEBFResult RemoveLogChannel(EEBFLogChannel aType) = 0;

    virtual EEBFResult SetComponentSeverity(char const* aComponent,
                                            EEBFLogSeverity aSeverity) = 0;

    virtual EEBFResult LogDebug(const char* aComponent, const char* aFormat,
                                ...) const = 0;
    virtual EEBFResult LogInfo(const char* aComponent, const char* aFormat,
                               ...) const = 0;
    virtual EEBFResult LogWarning(const char* aComponent, const char* aFormat,
                                  ...) const = 0;
    virtual EEBFResult LogError(const char* aComponent, const char* aFormat,
                                ...) const = 0;
    virtual EEBFResult LogPanic(const char* aComponent, const char* aFormat,
                                ...) const = 0;
    virtual std::istream& LogStream(const char* aComponent) const = 0;

public:
    static const char* StrEEBFLogChannel[];
};

#endif /* IEBFLOGGER_HPP_ */
