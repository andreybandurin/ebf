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
    virtual bool operator==(const IEBFLogChannel& aInstance) const {
        return mType == aInstance.mType;
    }
    bool IsReady() const { return mReady; }
    EEBFLogChannel Type() const { return mType; }

    virtual std::ostream& LogStream() = 0;
    virtual EEBFResult Out(const char* aStr) = 0;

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
    virtual EEBFResult AddLogChannel(EEBFLogChannel Type, const char* aPortName,
                                     uint32_t aBaudRate) = 0;
    virtual EEBFResult AddLogChannel(
        std::shared_ptr<IEBFLogChannel> aChannel) = 0;

    virtual EEBFResult RemoveLogChannel(EEBFLogChannel aType) = 0;

    virtual EEBFResult SetComponentSeverity(char const* aComponent,
                                            EEBFLogSeverity aSeverity) = 0;

    virtual EEBFResult LogTrace(const char* aComponent, const char* aFormat,
                                ...) const = 0;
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
    virtual std::ostream& LogStream() const = 0;

public:
    static const char* StrEEBFLogChannel[];
};

#endif /* IEBFLOGGER_HPP_ */
