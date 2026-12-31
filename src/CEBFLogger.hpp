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

#include <iostream>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <streambuf>
#include <thread>

#include "IEBFLogger.hpp"

namespace ebf {

#ifndef CEBFLOGGER_HPP_
#define CEBFLOGGER_HPP_

#define LOG_BUFFER_MAX_SIZE 4096
#define DATA_LEN 10
#define TIME_LEN 8
#define MS_LEN 3
#define SEVERITY_LEN 3
#define COMPONENT_LEN 10
#define SUFFIX_LEN 1
#define PREFIX_LEN                                                 \
    (DATA_LEN + 1 + TIME_LEN + 1 + MS_LEN + 1 + SEVERITY_LEN + 1 + \
     COMPONENT_LEN + SUFFIX_LEN + 1)

class CEBFLogger;

class CEBFChannelBuffer : public std::streambuf {
public:
    CEBFChannelBuffer(CEBFLogger& aLogger, EEBFLogSeverity aDefaultSeverity)
        : mLogger(aLogger), mDefaultSeverity(aDefaultSeverity) {}

    EEBFResult AddLogChannel(EEBFLogChannel aType);
    EEBFResult AddLogChannel(EEBFLogChannel Type, const char* aFilePathname);
    EEBFResult AddLogChannel(EEBFLogChannel Type, const char* aFilePathname,
                             char aSeparator);
    EEBFResult AddLogChannel(EEBFLogChannel Type, const char* aPortName,
                             uint32_t aBaudRate);
    EEBFResult AddLogChannel(std::shared_ptr<IEBFLogChannel> aChannel);

    EEBFResult RemoveLogChannel(EEBFLogChannel aType);
    EEBFResult RemoveLogChannel(EEBFLogChannel aType,
                                const std::string& aFileOrPortName);

    EEBFResult SetComponentSeverity(char const* aComponent,
                                    EEBFLogSeverity aSeverity);

    EEBFResult Log(const char* aFormat, va_list aArgs);
    EEBFResult Log(const char* aComponent, EEBFLogSeverity aSeverity,
                   const char* aFormat, va_list aArgs);
    EEBFResult LogStream(const char* aComponent, EEBFLogSeverity aSeverity,
                         const std::string& aMessage);

protected:
    EEBFResult out(const std::string& aStr);
    int overflow(int ch) override {

        if (ch == traits_type::eof()) {
            return traits_type::not_eof(ch);
        }

        mBuffer += static_cast<char>(ch);

        if (ch == '\n') {
            flush();
        }

        return ch;
    }
    int sync() override;
    EEBFResult flush();

protected:
    CEBFLogger& mLogger;
    std::list<std::shared_ptr<IEBFLogChannel>> mChannel;
    mutable std::mutex mMtx;
    std::string mBuffer;
    const EEBFLogSeverity mDefaultSeverity = EEBFLogSeverityInfo;
    std::map<std::string, EEBFLogSeverity> mComponentSeverity;
};

class CEBFThreadStreamBuffer : public std::streambuf {
public:
    explicit CEBFThreadStreamBuffer(CEBFLogger& aLogger);
    ~CEBFThreadStreamBuffer() override;
    void Begin(const char* aComponent, EEBFLogSeverity aSeverity);

protected:
    int overflow(int aChar) override;
    int sync() override;

private:
    EEBFResult Flush();

    CEBFLogger& mLogger;
    std::string mComponent;
    EEBFLogSeverity mSeverity = EEBFLogSeverityInfo;
    std::string mBuffer;
};

class CEBFThreadStream {
public:
    explicit CEBFThreadStream(CEBFLogger& aLogger)
        : mBuffer(aLogger), mStream(&mBuffer) {}

    CEBFThreadStreamBuffer mBuffer;
    std::ostream mStream;
};

class CEBFLogger : public IEBFLogger {
public:
    CEBFLogger(EEBFLogSeverity aDefaultSeverity = EEBFLogSeverityInfo)
        : IEBFLogger(&mChannelBuffer)
        , mChannelBuffer(*this, aDefaultSeverity) {}
    virtual ~CEBFLogger() = default;

    EEBFResult AddLogChannel(EEBFLogChannel aType) override {
        return mChannelBuffer.AddLogChannel(aType);
    }
    EEBFResult AddLogChannel(EEBFLogChannel aType,
                             const char* aFilePathname) override {
        return mChannelBuffer.AddLogChannel(aType, aFilePathname);
    }
    EEBFResult AddLogChannel(EEBFLogChannel aType, const char* aFilePathname,
                             char aSeparator) override {
        return mChannelBuffer.AddLogChannel(aType, aFilePathname, aSeparator);
    }
    EEBFResult AddLogChannel(
        std::shared_ptr<IEBFLogChannel> aChannel) override {
        return mChannelBuffer.AddLogChannel(aChannel);
    }
    EEBFResult AddLogChannel(EEBFLogChannel aType, const char* aPortName,
                             uint32_t aBaudRate) override {
        return mChannelBuffer.AddLogChannel(aType, aPortName, aBaudRate);
    }
    EEBFResult RemoveLogChannel(EEBFLogChannel aType) override {
        return mChannelBuffer.RemoveLogChannel(aType);
    }
    EEBFResult RemoveLogChannel(EEBFLogChannel aType,
                                const std::string& aName) override {
        return mChannelBuffer.RemoveLogChannel(aType, aName);
    }

    EEBFResult SetComponentSeverity(const char* aComponent,
                                    EEBFLogSeverity aSeverity) override {
        return mChannelBuffer.SetComponentSeverity(aComponent, aSeverity);
    }

    EEBFResult Log(const char* aFormat, ...) override;
    EEBFResult Log(char const* aComponent, EEBFLogSeverity aSeverity,
                   char const* aFormat, ...) override;
    EEBFResult LogTrace(const char* aComponent, char const* aFormat,
                        ...) override;
    std::ostream& Trace(const char* aComponent) override;
    EEBFResult LogDebug(const char* aComponent, char const* aFormat,
                        ...) override;
    std::ostream& Debug(const char* aComponent) override;
    EEBFResult LogInfo(const char* aComponent, char const* aFormat,
                       ...) override;
    std::ostream& Info(const char* aComponent) override;
    EEBFResult LogWarning(const char* aComponent, char const* aFormat,
                          ...) override;
    std::ostream& Warning(const char* aComponent) override;
    EEBFResult LogError(const char* aComponent, char const* aFormat,
                        ...) override;
    std::ostream& Error(const char* aComponent) override;
    EEBFResult LogPanic(const char* aComponent, char const* aFormat,
                        ...) override;
    std::ostream& Panic(const char* aComponent) override;

protected:
    EEBFResult init() override;

protected:
    CEBFChannelBuffer mChannelBuffer;

private:
    friend class CEBFThreadStreamBuffer;
    std::ostream& Stream(const char* aComponent, EEBFLogSeverity aSeverity);
    EEBFResult WriteStream(const char* aComponent, EEBFLogSeverity aSeverity,
                           const std::string& aMessage);

    std::mutex mThreadStreamMtx;
    std::map<std::thread::id, std::unique_ptr<CEBFThreadStream>> mThreadStreams;
};

class CEBFLogHelper {
public:
    static std::string Prefix(char const* aComponent,
                              EEBFLogSeverity aSeverity);
    static std::string CleanupLogStr(const std::string& aStr);
};

#define EBF_TRACE_FUNC() TRACE_FUNC(mEBF, EBF_COMPONENT_NAME);
#define EBF_LOG_TRACE(fmt, ...) \
    LOG_TRACE(mEBF, EBF_COMPONENT_NAME, fmt, __VA_ARGS__);
#define EBF_LOG_TRACE_NA(fmt) LOG_TRACE_NA(mEBF, EBF_COMPONENT_NAME, fmt);
#define EBF_LOG_DEBUG(fmt, ...) \
    LOG_DEBUG(mEBF, EBF_COMPONENT_NAME, fmt, __VA_ARGS__);
#define EBF_LOG_DEBUG_NA(fmt) LOG_DEBUG_NA(mEBF, EBF_COMPONENT_NAME, fmt);
#define EBF_LOG_INFO(...) LOG_INFO(mEBF, EBF_COMPONENT_NAME, __VA_ARGS__);
#define EBF_LOG_INFO_NA(fmt) LOG_INFO_NA(mEBF, EBF_COMPONENT_NAME, fmt);
#define EBF_LOG_WARNING(fmt, ...) \
    LOG_WARNING(mEBF, EBF_COMPONENT_NAME, fmt, __VA_ARGS__)
#define EBF_LOG_WARNING_NA(fmt) LOG_WARNING_NA(mEBF, EBF_COMPONENT_NAME, fmt)
#define EBF_LOG_ERROR(fmt, ...) \
    LOG_ERROR(mEBF, EBF_COMPONENT_NAME, fmt, __VA_ARGS__)
#define EBF_LOG_ERROR_NA(fmt) LOG_ERROR_NA(mEBF, EBF_COMPONENT_NAME, fmt)
#define EBF_LOG_PANIC(fmt, ...) \
    LOG_PANIC(mEBF, EBF_COMPONENT_NAME, fmt, __VA_ARGS__)
#define EBF_LOG_PANIC_NA(fmt) LOG_PANIC_NA(mEBF, EBF_COMPONENT_NAME, fmt)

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

}  // namespace ebf

#endif /* CEBFLOGGER_HPP_ */
