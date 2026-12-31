/*
 * IEBFLogger.hpp - Logging functionality iterface classes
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
 */

#ifndef IEBFLOGGER_HPP_
#define IEBFLOGGER_HPP_

#include <iostream>

#include "EBFGeneral.hpp"

namespace ebf {

class EBF_EXPORT IEBFLogChannel {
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
    virtual bool operator==(const IEBFLogChannel& aInstance) const {
        return mType == aInstance.mType;
    }
    bool IsReady() const { return mReady; }
    EEBFLogChannel Type() const { return mType; }

    virtual EEBFResult Out(const char* aStr) = 0;

protected:
    const EEBFLogChannel mType;
    bool mReady = false;

public:
    static const char* StrType(EEBFLogChannel aType);

private:
    static const char* StrEEBFLogChannel[];
};

class EBF_EXPORT IEBFLogger : public std::ostream {
protected:
    IEBFLogger(std::streambuf* streamBuf) : std::ostream(streamBuf) {}

public:
    static IEBFLogger* Create(
        EEBFLogSeverity aDefaultSeverity = EEBFLogSeverityInfo);
    IEBFLogger(const IEBFLogger&) = delete;
    IEBFLogger(IEBFLogger&&) = delete;
    virtual ~IEBFLogger() = default;

    IEBFLogger& operator=(const IEBFLogger&) = delete;
    IEBFLogger& operator=(IEBFLogger&&) = delete;

    virtual EEBFResult AddLogChannel(EEBFLogChannel aType) = 0;
    virtual EEBFResult AddLogChannel(EEBFLogChannel Type,
                                     const char* aFilePathname) = 0;
    virtual EEBFResult AddLogChannel(EEBFLogChannel Type,
                                     const char* aFilePathname,
                                     char aSeparator) = 0;
    virtual EEBFResult AddLogChannel(EEBFLogChannel Type, const char* aPortName,
                                     uint32_t aBaudRate) = 0;
    virtual EEBFResult AddLogChannel(
        std::shared_ptr<IEBFLogChannel> aChannel) = 0;

    virtual EEBFResult RemoveLogChannel(EEBFLogChannel aType) = 0;
    virtual EEBFResult RemoveLogChannel(EEBFLogChannel aType,
                                        const std::string& aName) = 0;

    virtual EEBFResult SetComponentSeverity(char const* aComponent,
                                            EEBFLogSeverity aSeverity) = 0;

    virtual EEBFResult Log(char const* aFormat, ...) = 0;
    virtual EEBFResult Log(char const* aComponent, EEBFLogSeverity aSeverity,
                           char const* aFormat, ...) = 0;
    virtual EEBFResult LogTrace(const char* aComponent, const char* aFormat,
                                ...) = 0;
    virtual std::ostream& Trace(const char* aComponent) = 0;
    virtual EEBFResult LogDebug(const char* aComponent, const char* aFormat,
                                ...) = 0;
    virtual std::ostream& Debug(const char* aComponent) = 0;
    virtual EEBFResult LogInfo(const char* aComponent, const char* aFormat,
                               ...) = 0;
    virtual std::ostream& Info(const char* aComponent) = 0;
    virtual EEBFResult LogWarning(const char* aComponent, const char* aFormat,
                                  ...) = 0;
    virtual std::ostream& Warning(const char* aComponent) = 0;
    virtual EEBFResult LogError(const char* aComponent, const char* aFormat,
                                ...) = 0;
    virtual std::ostream& Error(const char* aComponent) = 0;
    virtual EEBFResult LogPanic(const char* aComponent, const char* aFormat,
                                ...) = 0;
    virtual std::ostream& Panic(const char* aComponent) = 0;

protected:
    virtual EEBFResult init() = 0;
};

#ifdef _MSC_VER
#define PRETTY_FUNCTION __FUNCSIG__
#elif defined(__GNUC__)
#define PRETTY_FUNCTION __PRETTY_FUNCTION__
#elif defined(__clang__)
#define PRETTY_FUNCTION __PRETTY_FUNCTION__
#else
#define PRETTY_FUNCTION __func__
#endif

#define TRACE_FUNC(ebf, comp) \
    (ebf).Logger().LogTrace(comp, "%s", PRETTY_FUNCTION)
#define LOG_TRACE(ebf, comp, fmt, ...) \
    (ebf).Logger().LogTrace(comp, "%s: " fmt, PRETTY_FUNCTION, ##__VA_ARGS__)
#define LOG_TRACE_NA(ebf, comp, fmt) \
    (ebf).Logger().LogTrace(comp, "%s: %s", PRETTY_FUNCTION, fmt);
#define LOG_DEBUG(ebf, comp, fmt, ...) \
    (ebf).Logger().LogDebug(comp, "%s: " fmt, PRETTY_FUNCTION, ##__VA_ARGS__)
#define LOG_DEBUG_NA(ebf, comp, fmt) \
    (ebf).Logger().LogDebug(comp, "%s: %s", PRETTY_FUNCTION, fmt);
#define LOG_INFO(ebf, comp, fmt, ...) \
    (ebf).Logger().LogInfo(comp, "%s: " fmt, PRETTY_FUNCTION, ##__VA_ARGS__)
#define LOG_INFO_NA(ebf, comp, fmt) \
    (ebf).Logger().LogInfo(comp, "%s: %s", PRETTY_FUNCTION, fmt);
#define LOG_WARNING(ebf, comp, fmt, ...) \
    (ebf).Logger().LogWarning(comp, "%s: " fmt, PRETTY_FUNCTION, ##__VA_ARGS__)
#define LOG_WARNING_NA(ebf, comp, fmt) \
    (ebf).Logger().LogWarning(comp, "%s: %s", PRETTY_FUNCTION, fmt)
#define LOG_ERROR(ebf, comp, fmt, ...) \
    (ebf).Logger().LogError(comp, "%s: " fmt, PRETTY_FUNCTION, ##__VA_ARGS__)
#define LOG_ERROR_NA(ebf, comp, fmt) \
    (ebf).Logger().LogError(comp, "%s: %s", PRETTY_FUNCTION, fmt)
#define LOG_PANIC(ebf, comp, fmt, ...) \
    (ebf).Logger().LogPanic(comp, "%s: " fmt, PRETTY_FUNCTION, ##__VA_ARGS__)
#define LOG_PANIC_NA(ebf, comp, fmt) \
    (ebf).Logger().LogPanic(comp, "%s: %s", PRETTY_FUNCTION, fmt)

}  // namespace ebf

#endif /* IEBFLOGGER_HPP_ */
