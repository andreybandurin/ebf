/*****************************************************************************
 * CEBFLogger.hpp - EBF Logger functionality classes declaration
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

#include <fstream>
#include <iostream>
#include <list>
#include <map>
#include <mutex>
#include <sstream>

#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"

#ifndef CEBFLOGGER_HPP_
#define CEBFLOGGER_HPP_

#define LOG_BUFFER_MAX_SIZE 4096

class CEBFLogger : public IEBFLogger {
public:
    CEBFLogger(EEBFLogSeverity aDefaultSeverity = EEBFLogSeverityInfo)
        : mDefaultSeverity(aDefaultSeverity) {}
    virtual ~CEBFLogger() = default;

public:
    EEBFResult Init() override;

    EEBFResult AddLogChannel(EEBFLogChannel aType) override;
    EEBFResult AddLogChannel(EEBFLogChannel Type,
                             const char* aFilePathname) override;
    EEBFResult AddLogChannel(EEBFLogChannel Type, const char* aFilePathname,
                             char aSeparator) override;
    EEBFResult AddLogChannel(std::shared_ptr<IEBFLogChannel> aChannel) override;
    EEBFResult AddLogChannel(EEBFLogChannel Type, const char* aPortName,
                             uint32_t aBaudRate) override;
    EEBFResult RemoveLogChannel(EEBFLogChannel aType) override;

    EEBFResult SetComponentSeverity(const char* aComponent,
                                    EEBFLogSeverity aSeverity) override;

    EEBFResult LogTrace(const char* aComponent, char const* aFormat,
                        ...) const override;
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
    std::ostream& LogStream() const override;

protected:
    virtual EEBFResult logString(const char* aStr) const;

protected:
    std::list<std::shared_ptr<IEBFLogChannel>> mChannel;
    mutable std::mutex mMutex;
    const EEBFLogSeverity mDefaultSeverity = EEBFLogSeverityInfo;
#ifdef EBF_USE_COMPONENT_LOG_SEVERITY
    std::map<std::string, EEBFLogSeverity> mComponentSeverity;
    mutable std::mutex mComponentSeverityMtx;
#endif
    std::shared_ptr<std::stringstream> mStream;
};

class CEBFLogChannelDummy : public IEBFLogChannel {
public:
    CEBFLogChannelDummy() : IEBFLogChannel(EEBFLogChannelDummy) {}
    virtual ~CEBFLogChannelDummy() {}

    std::ostream& LogStream() override {
        mSs.clear();
        return mSs;
    }
    EEBFResult Out(const char*) override { return EEBFResOk; }

protected:
    std::stringstream mSs;
};

class CEBFLogChannelConsole : public IEBFLogChannel {
public:
    CEBFLogChannelConsole() : IEBFLogChannel(EEBFLogChannelConsole) {}
    virtual ~CEBFLogChannelConsole() {}

    std::ostream& LogStream() override { return std::cout; }
    EEBFResult Out(const char* aStr) override {
        std::cout << aStr;
        return EEBFResOk;
    }
};

class CEBFLogChannelCSVFile;
class CEBFLogChannelFile : public IEBFLogChannel {
public:
    CEBFLogChannelFile(const char* aFileName,
                       EEBFLogChannel aType = EEBFLogChannelFile)
        : IEBFLogChannel(aType)
        , mFileName(aFileName)
        , mFile(new std::fstream) {}
    virtual ~CEBFLogChannelFile() {}

    EEBFResult Init() override;
    const std::string& FileName() const { return mFileName; }
    bool operator==(const IEBFLogChannel& aInstance) const override {
        bool ret = false;

        try {
            const auto& castedChannel =
                dynamic_cast<const CEBFLogChannelFile&>(aInstance);

            ret = IEBFLogChannel::operator==(aInstance) &&
                  mFileName == castedChannel.FileName();
        } catch (...) {}

        return ret;
    }

    std::ostream& LogStream() override { return *mFile; }
    EEBFResult Out(char const* aStr) override;

protected:
    const std::string mFileName;
    mutable std::mutex mMutex;
    std::unique_ptr<std::fstream> mFile;
};

class CEBFLogChannelCSVFile : public CEBFLogChannelFile {
public:
    CEBFLogChannelCSVFile(const char* aFileName, char aSeparator)
        : CEBFLogChannelFile(aFileName, EEBFLogChannelCSVFile)
        , mSeparator(aSeparator) {}
    virtual ~CEBFLogChannelCSVFile() {}

protected:
    EEBFResult Out(char const* aStr) override;

protected:
    const char mSeparator;
};

class CEBFLogHelper {
public:
    static uint32_t prepareLogStr(char const* aComponent,
                                  EEBFLogSeverity aSeverity, char* aBuf);
    static uint32_t cleanupLogStr(char* aBuf, uint32_t aMaxSize);
};

#define EBF_TRACE_FUNC() TRACE_FUNC(mEBF, EBF_COMPONENT);
#define EBF_LOG_TRACE(fmt, ...) \
    LOG_TRACE(mEBF, EBF_COMPONENT, fmt, __VA_ARGS__);
#define EBF_LOG_TRACE_NA(fmt) LOG_TRACE_NA(mEBF, EBF_COMPONENT, fmt);
#define EBF_LOG_DEBUG(fmt, ...) \
    LOG_DEBUG(mEBF, EBF_COMPONENT, fmt, __VA_ARGS__);
#define EBF_LOG_DEBUG_NA(fmt) LOG_DEBUG_NA(mEBF, EBF_COMPONENT, fmt);
#define EBF_LOG_INFO(...) LOG_INFO(mEBF, EBF_COMPONENT, __VA_ARGS__);
#define EBF_LOG_INFO_NA(fmt) LOG_INFO_NA(mEBF, EBF_COMPONENT, fmt);
#define EBF_LOG_WARNING(fmt, ...) \
    LOG_WARNING(mEBF, EBF_COMPONENT, fmt, __VA_ARGS__)
#define EBF_LOG_WARNING_NA(fmt) LOG_WARNING_NA(mEBF, EBF_COMPONENT, fmt)
#define EBF_LOG_ERROR(fmt, ...) LOG_ERROR(mEBF, EBF_COMPONENT, fmt, __VA_ARGS__)
#define EBF_LOG_ERROR_NA(fmt) LOG_ERROR_NA(mEBF, EBF_COMPONENT, fmt)
#define EBF_LOG_PANIC(fmt, ...) LOG_PANIC(mEBF, EBF_COMPONENT, fmt, __VA_ARGS__)
#define EBF_LOG_PANIC_NA(fmt) LOG_PANIC_NA(mEBF, EBF_COMPONENT, fmt)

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
                 _a2, _a1, _a0)                                                \
    (x, ##VA_ARGS)

#endif /* CEBFLOGGER_HPP_ */
