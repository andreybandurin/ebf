/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#include <fstream>
#include <iostream>
#include <list>
#include <map>
#include <mutex>

#include "IEBFLogger.hpp"

#ifndef CEBFLOGGER_HPP_
#define CEBFLOGGER_HPP_

#define LOG_BUFFER_MAX_SIZE 4096

class CEBFLogger : public IEBFLogger {
public:
    CEBFLogger(EEBFLogSeverity aDefaultSeverity = EEBFLogSeverityInfo)
        : mDefaultSeverity(aDefaultSeverity) {}
    virtual ~CEBFLogger() {}

public:
    EEBFResult Init() override;

    EEBFResult AddLogChannel(EEBFLogChannel aType) override;
    EEBFResult AddLogChannel(EEBFLogChannel Type,
                             const char* aFilePathname) override;
    EEBFResult AddLogChannel(EEBFLogChannel Type, const char* aFilePathname,
                             char aSeparator) override;
    EEBFResult AddLogChannel(std::shared_ptr<IEBFLogChannel> aChannel) override;
    EEBFResult RemoveLogChannel(EEBFLogChannel aType) override;

    EEBFResult SetComponentSeverity(const char* aComponent,
                                    EEBFLogSeverity aSeverity) override;

    EEBFResult LogDebug(const char* aComponent, char const* aFormat,
                        ...) const override;
    EEBFResult LogInfo(const char* aComponent, char const* aFormat,
                       ...) const override;
    EEBFResult LogWarning(const char* aComponent, char const* aFormat,
                          ...) const override;
    EEBFResult LogError(const char* aComponent, char const* aFormat,
                        ...) const override;
    EEBFResult LogPanic(const char* aComponent, char const* aFormat,
                        ...) const override;
    std::istream& LogStream(const char* aComponent) const override;

protected:
    virtual EEBFResult logString(const char* aStr) const;

protected:
    std::list<std::shared_ptr<IEBFLogChannel>> mChannel;
    mutable std::mutex mMutex;
    const EEBFLogSeverity mDefaultSeverity = EEBFLogSeverityInfo;
#ifdef ENABLE_USE_COMPONENT_LOG_SEVERITY
    std::map<std::string, EEBFLogSeverity> mComponentSeverity;
    mutable std::mutex mComponentSeverityMtx;
#endif
};

class CEBFLogChannelDummy : public IEBFLogChannel {
public:
    CEBFLogChannelDummy() : IEBFLogChannel(EEBFLogChannelDummy) {}
    virtual ~CEBFLogChannelDummy() {}

    EEBFResult out(const char*) const override { return EEBFResOk; }
};

class CEBFLogChannelConsole : public IEBFLogChannel {
public:
    CEBFLogChannelConsole() : IEBFLogChannel(EEBFLogChannelConsole) {}
    virtual ~CEBFLogChannelConsole() {}

    EEBFResult out(const char* aStr) const override {
        std::cout << aStr;
        return EEBFResOk;
    }
};

class CEBFLogChannelCSVFile;
class CEBFLogChannelFile : public IEBFLogChannel {
public:
    CEBFLogChannelFile(const char* aFileName,
                EEBFLogChannel aType = EEBFLogChannelFile)
        : IEBFLogChannel(aType),
          mFileName(aFileName),
          mFile(new std::fstream) {}
    virtual ~CEBFLogChannelFile() {}

    const std::string& FileName() const { return mFileName; }
    bool operator==(const CEBFLogChannelFile& aInstance) const override {
        return IEBFLogChannel::operator ==(aInstance) && mFileName == aInstance.mFileName;
    }
    bool operator==(const CEBFLogChannelCSVFile& aInstance) const override {
        return IEBFLogChannel::operator ==(aInstance) && mFileName == aInstance.mFileName;
    }

    EEBFResult Init() override;
    EEBFResult out(char const* aStr) const override;

protected:
    const std::string mFileName;
    mutable std::mutex mMutex;
    std::unique_ptr<std::fstream> mFile;
};

class CEBFLogChannelCSVFile : public CEBFLogChannelFile {
public:
    CEBFLogChannelCSVFile(const char* aFileName, char aSeparator)
        : CEBFLogChannelCSVFile(aFileName, EEBFLogChannelCSVFile),
          mSeparator(aSeparator) {}
    virtual ~CEBFLogChannelCSVFile() {}

    EEBFResult out(char const* aStr) const override;
    bool operator==(const IEBFLogChannelFile& aInstance) const override {
        return IEBFLogChannelFile::operator ==(aInstance);
    }
    bool operator==(const IEBFLogChannelCSVFile& aInstance) const override {
        return IEBFLogChannelFile::operator ==(aInstance);
    }

protected:
    const char mSeparator;
};

class LogHelper {
public:
    static void prepareLogStr(char const* aComponent, EEBFLogSeverity aSeverity,
                              char* aBuf);
};

#define EBF_TRACE_FUNC() TRACE_FUNC(mEBF, EBF_COMPONENT);
#define EBF_LOG_DEBUG(...) LOG_DEBUG(mEBF, EBF_COMPONENT, __VA_ARGS__);
#define EBF_LOG_DEBUG_NA(fmt) LOG_DEBUG_NA(mEBF, EBF_COMPONENT, fmt);
#define EBF_LOG_INFO(fmt, ...) LOG_INFO(mEBF, EBF_COMPONENT, fmt, __VA_ARGS__);
#define EBF_LOG_INFO_NA(fmt) LOG_INFO_NA(mEBF, EBF_COMPONENT, fmt);
#define EBF_LOG_WARNING(fmt, ...) \
    LOG_WARNING(mEBF, EBF_COMPONENT, fmt, __VA_ARGS__);
#define EBF_LOG_WARNING_NA(fmt) LOG_WARNING_NA(mEBF, EBF_COMPONENT, fmt);
#define EBF_LOG_ERROR(fmt, ...) \
    LOG_ERROR(mEBF, EBF_COMPONENT, fmt, __VA_ARGS__);
#define EBF_LOG_ERROR_NA(fmt) LOG_ERROR_NA(mEBF, EBF_COMPONENT, fmt);
#define EBF_LOG_PANIC(fmt, ...) \
    LOG_PANIC(mEBF, EBF_COMPONENT, fmt, __VA_ARGS__);
#define EBF_LOG_PANIC_NA(fmt) LOG_PANIC_NA(mEBF, EBF_COMPONENT, fmt);

#define _a0(comp, ...)
#define _a1(comp, a) comp << a
#define _a2(comp, a, ...) comp << a _a1(comp, VA_ARGS)
#define _a3(comp, a, ...) comp << a _a2(comp, VA_ARGS)
#define _a4(comp, a, ...) comp << a _a3(comp, VA_ARGS)
#define _a5(comp, a, ...) comp << a _a4(comp, VA_ARGS)
#define _a6(comp, a, ...) comp << a _a5(comp, VA_ARGS)
#define _a7(comp, a, ...) comp << a _a6(comp, VA_ARGS)
#define _a8(comp, a, ...) comp << a _a7(comp, VA_ARGS)
#define _a9(comp, a, ...) comp << a _a8(comp, VA_ARGS)
#define _a10(comp, a, ...) comp << a _a9(comp, VA_ARGS)
#define LOG_STREAM(comp, ...)                                                  \
    _GET_NTH_ARG("ignored", ##VA_ARGS, _10, _a9, _a8, _a7, _a6, _a5, _a4, _a3, \
                 _a2, _a1, _a0)(x, ##VA_ARGS)

#endif /* CEBFLOGGER_HPP_ */
