/*****************************************************************************
 * CEBFLogger.cpp - EBF Logger functionality implementation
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

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <ctime>
#include <vector>

#include <string.h>
#include <time.h>

#include "CEBFLogChannel.hpp"
#include "CEBFLogger.hpp"
#include "IEBFrameworkInternal.hpp"

namespace ebf {

using namespace std;

/*
 * Log string format:
 *  'dd:mm:yyyy hh:mm:ss:mmm [S] component : log\n'
 */

#define STR_(X) #X
#define STR(X) STR_(X)

char const* IEBFLogChannel::StrEEBFLogChannel[] = {
    "EEBFLogChannelDummy",        "EEBFLogChannelConsole", "EEBFLogChannelUART",
    "EEBFLogChannelFile",         "EEBFLogChannelCSVFile", "EEBFLogChannelMax",
    "EEEBFLogChannelCustomOffset"};

const char* IEBFLogChannel::StrType(EEBFLogChannel aType) {
    const char* ret = nullptr;

    static_assert(
        sizeof(IEBFLogChannel::StrEEBFLogChannel) /
                sizeof(IEBFLogChannel::StrEEBFLogChannel[0]) ==
            EEBFLogChannelMax + 2,
        "IEBFLogger::StrEEBFLogChannel & EEBFLogChannel size mismatch");

    if (aType <= EEBFLogChannelMax) {
        ret = StrEEBFLogChannel[static_cast<int>(aType)];
    } else if (aType < 0) {
        ret = "-";
    } else {
        ret = StrEEBFLogChannel[static_cast<int>(EEBFLogChannelMax) + 1];
    }

    return ret;
}

EEBFResult CEBFChannelBuffer::AddLogChannel(EEBFLogChannel aType) {
    EEBFResult ret = EEBFResNotSupported;

    {
        lock_guard<mutex> lock(mMtx);
        (void)lock;

        switch (aType) {
            case EEBFLogChannelDummy:
                for (const auto& channel : mChannel) {
                    if (EEBFLogChannelDummy == channel->Type()) {
                        ret = EEBFResAlreadyExists;
                        break;
                    }
                }

                if (ret != EEBFResAlreadyExists) {
                    mChannel.emplace_back(new CEBFLogChannelDummy);
                    ret = mChannel.back()->Init();
                }
                break;

            case EEBFLogChannelConsole:
                for (const auto& channel : mChannel) {
                    if (EEBFLogChannelConsole == channel->Type()) {
                        ret = EEBFResAlreadyExists;
                        break;
                    }
                }

                if (ret != EEBFResAlreadyExists) {
                    mChannel.emplace_back(new CEBFLogChannelConsole);
                    ret = mChannel.back()->Init();
                }
                break;

            case EEBFLogChannelFile:
            case EEBFLogChannelCSVFile:
            case EEBFLogChannelUART:
                ret = EEBFResInvalidArgument;
                break;

            case EEBFLogChannelMax:
            default:
                ret = EEBFResNotSupported;
                break;
        }
    }

    if (EEBFResOk == ret) {
        mLogger.LogInfo(EBF_COMPONENT_NAME, "%s: Log channel %s created",
                        PRETTY_FUNCTION, IEBFLogChannel::StrType(aType));
    } else {
        mLogger.LogError(EBF_COMPONENT_NAME,
                         "%s: Cannot create log channel %s, error: %s!",
                         PRETTY_FUNCTION, IEBFLogChannel::StrType(aType),
                         StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFChannelBuffer::AddLogChannel(EEBFLogChannel aType,
                                            const char* aFilePathname) {
    EEBFResult ret = EEBFResNotSupported;

    {
        lock_guard<mutex> lock(mMtx);
        (void)lock;

        switch (aType) {
            case EEBFLogChannelDummy:
            case EEBFLogChannelConsole:
            case EEBFLogChannelCSVFile:
            case EEBFLogChannelUART:
                ret = EEBFResInvalidArgument;
                break;

            case EEBFLogChannelFile: {
                for (const auto& channel : mChannel) {
                    auto castedChannel =
                        dynamic_pointer_cast<const CEBFLogChannelFile>(channel);

                    if ((EEBFLogChannelFile == channel->Type() ||
                         EEBFLogChannelCSVFile == channel->Type()) &&
                        castedChannel &&
                        castedChannel->FileName() == aFilePathname) {
                        ret = EEBFResAlreadyExists;
                        break;
                    }
                }

                if (ret != EEBFResAlreadyExists) {
                    mChannel.emplace_back(
                        new CEBFLogChannelFile(aFilePathname));
                    ret = mChannel.back()->Init();
                }
            } break;

            case EEBFLogChannelMax:
            default:
                ret = EEBFResNotSupported;
                break;
        }
    }

    if (EEBFResOk == ret) {
        mLogger.LogInfo(EBF_COMPONENT_NAME, "%s: Log channel %s created",
                        PRETTY_FUNCTION, IEBFLogChannel::StrType(aType));
    } else {
        mLogger.LogError(EBF_COMPONENT_NAME,
                         "%s: Cannot create log channel %s, error: %s!",
                         PRETTY_FUNCTION, IEBFLogChannel::StrType(aType),
                         StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFChannelBuffer::AddLogChannel(EEBFLogChannel aType,
                                            char const* aFilePathname,
                                            char aSeparator) {
    EEBFResult ret = EEBFResNotSupported;

    {
        lock_guard<mutex> lock(mMtx);
        (void)lock;

        switch (aType) {
            case EEBFLogChannelDummy:
            case EEBFLogChannelConsole:
            case EEBFLogChannelFile:
            case EEBFLogChannelUART:
                ret = EEBFResInvalidArgument;
                break;

            case EEBFLogChannelCSVFile: {
                for (const auto& channel : mChannel) {
                    auto castedChannel =
                        dynamic_pointer_cast<const CEBFLogChannelFile>(channel);

                    if ((EEBFLogChannelFile == channel->Type() ||
                         EEBFLogChannelCSVFile == channel->Type()) &&
                        castedChannel &&
                        castedChannel->FileName() == aFilePathname) {
                        ret = EEBFResAlreadyExists;
                        break;
                    }
                }

                if (ret != EEBFResAlreadyExists) {
                    mChannel.emplace_back(
                        new CEBFLogChannelCSVFile(aFilePathname, aSeparator));
                    ret = mChannel.back()->Init();
                }
            } break;

            case EEBFLogChannelMax:
            default:
                ret = EEBFResNotSupported;
                break;
        }
    }

    if (EEBFResOk == ret) {
        mLogger.LogInfo(EBF_COMPONENT_NAME,
                        "%s: Log channel %s created, file: %s", PRETTY_FUNCTION,
                        IEBFLogChannel::StrType(aType), aFilePathname);
    } else {
        mLogger.LogError(
            EBF_COMPONENT_NAME,
            "%s: Cannot create log channel %s, file: %s, error: %s!",
            PRETTY_FUNCTION, IEBFLogChannel::StrType(aType), aFilePathname,
            StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFChannelBuffer::AddLogChannel(EEBFLogChannel aType,
                                            const char* aPortName,
                                            uint32_t aBaudRate) {
    EEBFResult ret = EEBFResNotSupported;

    {
        lock_guard<mutex> lock(mMtx);
        (void)lock;

        switch (aType) {
            case EEBFLogChannelDummy:
            case EEBFLogChannelConsole:
            case EEBFLogChannelFile:
            case EEBFLogChannelCSVFile:
                ret = EEBFResInvalidArgument;
                break;

            case EEBFLogChannelUART: {
                for (const auto& channel : mChannel) {
                    auto castedChannel =
                        dynamic_pointer_cast<const CEBFLogChannelUART>(channel);

                    if (EEBFLogChannelUART == channel->Type() &&
                        castedChannel &&
                        castedChannel->PortName() == aPortName) {
                        ret = EEBFResAlreadyExists;
                        break;
                    }
                }

                if (ret != EEBFResAlreadyExists) {
                    mChannel.emplace_back(
                        new CEBFLogChannelUART(aPortName, aBaudRate));
                    ret = mChannel.back()->Init();
                }
            } break;

            case EEBFLogChannelMax:
                ret = EEBFResNotSupported;
                break;

            default:
                ret = EEBFResNotSupported;
                break;
        }
    }

    if (EEBFResOk == ret) {
        mLogger.LogInfo(EBF_COMPONENT_NAME, "%s: Log channel %s created",
                        PRETTY_FUNCTION, IEBFLogChannel::StrType(aType));
    } else {
        mLogger.LogError(EBF_COMPONENT_NAME,
                         "%s: Cannot create log channel %s, error: %s!",
                         PRETTY_FUNCTION, IEBFLogChannel::StrType(aType),
                         StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFChannelBuffer::AddLogChannel(
    std::shared_ptr<IEBFLogChannel> aChannel) {
    EEBFResult ret = EEBFResOk;

    if (!aChannel) {
        ret = EEBFResInvalidArgument;
        mLogger.LogError(EBF_COMPONENT_NAME, "%s: empty channel!",
                         PRETTY_FUNCTION);
    } else

    {
        lock_guard<mutex> lock(mMtx);
        (void)lock;

        for (const auto& channel : mChannel) {
            if (*aChannel == *channel) {
                ret = EEBFResAlreadyExists;
                break;
            }
        }

        if (ret != EEBFResAlreadyExists) {
            mChannel.emplace_back(aChannel);
            ret = mChannel.back()->Init();
        }
    }

    if (EEBFResOk == ret) {
        mLogger.LogInfo(EBF_COMPONENT_NAME, "%s: Log channel %s created",
                        PRETTY_FUNCTION,
                        IEBFLogChannel::StrType(aChannel->Type()));
    } else if (aChannel) {
        mLogger.LogError(
            EBF_COMPONENT_NAME, "%s: Cannot create log channel %s, error: %s!",
            PRETTY_FUNCTION, IEBFLogChannel::StrType(aChannel->Type()),
            StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFChannelBuffer::RemoveLogChannel(EEBFLogChannel aType) {
    EEBFResult ret = EEBFResNoEntity;

    switch (aType) {
        case EEBFLogChannelMax:
            ret = EEBFResNotSupported;
            break;

        case EEBFLogChannelDummy:
        case EEBFLogChannelConsole: {
            case EEBFLogChannelFile:
            case EEBFLogChannelCSVFile:
            case EEBFLogChannelUART:
            default:
                lock_guard<mutex> lock(mMtx);
                (void)lock;

                mChannel.remove_if(
                    [aType](const shared_ptr<IEBFLogChannel>& channel) {
                        return channel->Type() == aType;
                    });
                ret = EEBFResOk;
        } break;
    }

    if (EEBFResOk == ret) {
        mLogger.LogInfo(EBF_COMPONENT_NAME, "%s: Log channel %s removed",
                        PRETTY_FUNCTION, IEBFLogChannel::StrType(aType));
    } else {
        mLogger.LogError(EBF_COMPONENT_NAME,
                         "%s: Cannot remove log channel %s, error: %s!",
                         PRETTY_FUNCTION, IEBFLogChannel::StrType(aType),
                         StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFChannelBuffer::RemoveLogChannel(
    EEBFLogChannel aType, const std::string& aFileOrPortName) {
    EEBFResult ret = EEBFResNoEntity;

    switch (aType) {
        case EEBFLogChannelDummy:
        case EEBFLogChannelConsole:
            ret = EEBFResInvalidArgument;
            break;

        case EEBFLogChannelFile:
        case EEBFLogChannelCSVFile: {
            lock_guard<mutex> lock(mMtx);
            (void)lock;

            mChannel.remove_if([&](const shared_ptr<IEBFLogChannel>& channel) {
                return channel->Type() == aType &&
                       dynamic_pointer_cast<CEBFLogChannelFile>(channel)
                               ->FileName() == aFileOrPortName;
            });
            ret = EEBFResOk;
        } break;

        case EEBFLogChannelUART: {
            lock_guard<mutex> lock(mMtx);
            (void)lock;

            mChannel.remove_if([&](const shared_ptr<IEBFLogChannel>& channel) {
                return channel->Type() == aType &&
                       dynamic_pointer_cast<CEBFLogChannelUART>(channel)
                               ->PortName() == aFileOrPortName;
            });
            ret = EEBFResOk;
        } break;

        case EEBFLogChannelMax:
        default:
            ret = EEBFResNotSupported;
            break;
    }

    if (EEBFResOk == ret) {
        mLogger.LogInfo(EBF_COMPONENT_NAME, "%s: Log channel %s removed",
                        PRETTY_FUNCTION, IEBFLogChannel::StrType(aType));
    } else {
        mLogger.LogError(EBF_COMPONENT_NAME,
                         "%s: Cannot remove log channel %s, error: %s!",
                         PRETTY_FUNCTION, IEBFLogChannel::StrType(aType),
                         StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFChannelBuffer::SetComponentSeverity(char const* aComponent,
                                                   EEBFLogSeverity aSeverity) {
    EEBFResult ret = EEBFResOk;

    if (aComponent && strlen(aComponent) > 0) {
        lock_guard<mutex> lock(mMtx);
        (void)lock;

        mComponentSeverity[string(aComponent)] = aSeverity;
    } else {
        ret = EEBFResInvalidArgument;
    }

    return ret;
}

EEBFResult CEBFChannelBuffer::Log(const char* aFormat, va_list aArgs) {
    EEBFResult ret = EEBFResOk;
    string buf;
    int size = 0;
    va_list argsCpy;

    do {
        va_copy(argsCpy, aArgs);
        size = vsnprintf(nullptr, 0, aFormat, argsCpy);
        va_end(argsCpy);

        if (size < 0) {
            ret = EEBFResInvalidArgument;
            break;
        }

        buf.resize(size, '\0');
        vsnprintf(&buf[0], size + 1, aFormat, aArgs);

        {
            lock_guard<mutex> lock(mMtx);
            (void)lock;

            ret = out(buf);
        }
    } while (0);

    return ret;
}

EEBFResult CEBFChannelBuffer::Log(const char* aComponent,
                                  EEBFLogSeverity aSeverity,
                                  const char* aFormat, va_list aArgs) {
    EEBFResult ret = EEBFResOk;
    EEBFLogSeverity allowedSeverity(mDefaultSeverity);

    do {
        string prefix = CEBFLogHelper::Prefix(aComponent, aSeverity);
        string buf;
        int size = 0;
        va_list argsCpy;

        va_copy(argsCpy, aArgs);
        size = vsnprintf(nullptr, 0, aFormat, argsCpy);
        va_end(argsCpy);

        if (size < 0) {
            ret = EEBFResInvalidArgument;
            break;
        }

        buf.resize(size, '\0');
        vsnprintf(&buf[0], size + 1, aFormat, aArgs);

        if (strcmp(aComponent, EBF_COMPONENT_NAME) == 0) {
            buf = CEBFLogHelper::CleanupLogStr(buf);
        }

        while (buf.size() && '\n' == buf.back()) {
            buf.pop_back();
        }
        buf += "\n";

        {
            lock_guard<mutex> lock(mMtx);
            (void)lock;

            /* Check component log severity */
            auto it = mComponentSeverity.find(string(aComponent));
            if (it != mComponentSeverity.end()) {
                allowedSeverity = it->second;
            }

            if (aSeverity >= allowedSeverity) {
                ret = out(prefix + buf);
            }
        }
    } while (0);

    return ret;
}

EEBFResult CEBFChannelBuffer::LogStream(const char* aComponent,
                                        EEBFLogSeverity aSeverity,
                                        const std::string& aMessage) {
    EEBFResult ret = EEBFResOk;
    EEBFLogSeverity allowedSeverity(mDefaultSeverity);

    if (!aComponent) {
        ret = EEBFResInvalidArgument;
    } else {
        std::string message(aMessage);
        while (!message.empty() && '\n' == message.back()) {
            message.pop_back();
        }
        message += "\n";

        if (strcmp(aComponent, EBF_COMPONENT_NAME) == 0) {
            message = CEBFLogHelper::CleanupLogStr(message);
        }

        const std::string prefix = CEBFLogHelper::Prefix(aComponent, aSeverity);

        {
            lock_guard<mutex> lock(mMtx);
            (void)lock;

            auto it = mComponentSeverity.find(std::string(aComponent));
            if (it != mComponentSeverity.end()) {
                allowedSeverity = it->second;
            }

            if (aSeverity >= allowedSeverity) {
                ret = out(prefix + message);
            }
        }
    }

    return ret;
}

int CEBFChannelBuffer::sync() {
    return flush() == EEBFResOk ? 0 : -1;
}

EEBFResult CEBFChannelBuffer::flush() {
    EEBFResult ret = EEBFResOk;

    if (!mBuffer.empty()) {
        lock_guard<mutex> lock(mMtx);
        (void)lock;

        ret = out(mBuffer);
        mBuffer.clear();
    }

    return ret;
}

EEBFResult CEBFChannelBuffer::out(const string& aStr) {
    EEBFResult ret = EEBFResOk;

    if (!aStr.empty()) {
        for (auto& channel : mChannel) {
            if (channel->IsReady()) {
                const EEBFResult channelResult = channel->Out(aStr.c_str());
                if (ret == EEBFResOk && channelResult != EEBFResOk) {
                    ret = channelResult;
                }
            }
        }
    }

    return ret;
}

CEBFThreadStreamBuffer::CEBFThreadStreamBuffer(CEBFLogger& aLogger)
    : mLogger(aLogger) {}

CEBFThreadStreamBuffer::~CEBFThreadStreamBuffer() {
    (void)Flush();
}

void CEBFThreadStreamBuffer::Begin(const char* aComponent,
                                   EEBFLogSeverity aSeverity) {
    /* Finish an unterminated previous message before starting a new one. */
    (void)Flush();
    mComponent = aComponent ? aComponent : "";
    mSeverity = aSeverity;
}

int CEBFThreadStreamBuffer::overflow(int aChar) {
    if (traits_type::eof() == aChar) {
        return traits_type::not_eof(aChar);
    }

    mBuffer += static_cast<char>(aChar);
    if ('\n' == aChar && Flush() != EEBFResOk) {
        return traits_type::eof();
    }

    return aChar;
}

int CEBFThreadStreamBuffer::sync() {
    return Flush() == EEBFResOk ? 0 : -1;
}

EEBFResult CEBFThreadStreamBuffer::Flush() {
    EEBFResult ret = EEBFResOk;

    if (!mBuffer.empty()) {
        ret = mLogger.WriteStream(mComponent.c_str(), mSeverity, mBuffer);
        mBuffer.clear();
    }

    return ret;
}

IEBFLogger* IEBFLogger::Create(EEBFLogSeverity aDefaultSeverity) {
    IEBFLogger* ret = nullptr;

    try {
        ret = new CEBFLogger(aDefaultSeverity);
        if (ret) {
            auto res = ret->init();

            if (res != EEBFResOk) {
                delete ret;
                ret = nullptr;
            }
        }
    } catch (...) {
        delete ret;
        ret = nullptr;
    }

    return ret;
}

std::ostream& CEBFLogger::Stream(const char* aComponent,
                                 EEBFLogSeverity aSeverity) {
    const std::thread::id threadId = std::this_thread::get_id();
    lock_guard<mutex> lock(mThreadStreamMtx);
    auto it = mThreadStreams.find(threadId);
    (void)lock;

    if (it == mThreadStreams.end()) {
        it = mThreadStreams
                 .emplace(threadId, std::unique_ptr<CEBFThreadStream>(
                                        new CEBFThreadStream(*this)))
                 .first;
    }

    it->second->mStream.clear();
    it->second->mBuffer.Begin(aComponent, aSeverity);

    return it->second->mStream;
}

EEBFResult CEBFLogger::WriteStream(const char* aComponent,
                                   EEBFLogSeverity aSeverity,
                                   const std::string& aMessage) {
    return mChannelBuffer.LogStream(aComponent, aSeverity, aMessage);
}

EEBFResult CEBFLogger::Log(char const* aFormat, ...) {
    EEBFResult ret = EEBFResOk;
    va_list args;

    va_start(args, aFormat);
    ret = mChannelBuffer.Log(aFormat, args);
    va_end(args);

    return ret;
}

EEBFResult CEBFLogger::Log(char const* aComponent, EEBFLogSeverity aSeverity,
                           char const* aFormat, ...) {
    EEBFResult ret = EEBFResOk;
    va_list args;

    va_start(args, aFormat);
    ret = mChannelBuffer.Log(aComponent, aSeverity, aFormat, args);
    va_end(args);

    return ret;
}

EEBFResult CEBFLogger::LogTrace(char const* aComponent, char const* aFormat,
                                ...) {
    EEBFResult ret = EEBFResOk;
    va_list args;

    va_start(args, aFormat);
    ret = mChannelBuffer.Log(aComponent, EEBFLogSeverityTrace, aFormat, args);
    va_end(args);

    return ret;
}

ostream& CEBFLogger::Trace(const char* aComponent) {
    return Stream(aComponent, EEBFLogSeverityTrace);
}

EEBFResult CEBFLogger::LogDebug(char const* aComponent, char const* aFormat,
                                ...) {
    EEBFResult ret = EEBFResOk;
    va_list args;

    va_start(args, aFormat);
    ret = mChannelBuffer.Log(aComponent, EEBFLogSeverityDebug, aFormat, args);
    va_end(args);

    return ret;
}

ostream& CEBFLogger::Debug(const char* aComponent) {
    return Stream(aComponent, EEBFLogSeverityDebug);
}

EEBFResult CEBFLogger::LogInfo(char const* aComponent, char const* aFormat,
                               ...) {
    EEBFResult ret = EEBFResOk;
    va_list args;

    va_start(args, aFormat);
    ret = mChannelBuffer.Log(aComponent, EEBFLogSeverityInfo, aFormat, args);
    va_end(args);

    return ret;
}

ostream& CEBFLogger::Info(const char* aComponent) {
    return Stream(aComponent, EEBFLogSeverityInfo);
}

EEBFResult CEBFLogger::LogWarning(char const* aComponent, char const* aFormat,
                                  ...) {
    EEBFResult ret = EEBFResOk;
    va_list args;

    va_start(args, aFormat);
    ret = mChannelBuffer.Log(aComponent, EEBFLogSeverityWarning, aFormat, args);
    va_end(args);

    return ret;
}

ostream& CEBFLogger::Warning(const char* aComponent) {
    return Stream(aComponent, EEBFLogSeverityWarning);
}

EEBFResult CEBFLogger::LogError(char const* aComponent, char const* aFormat,
                                ...) {
    EEBFResult ret = EEBFResOk;
    va_list args;

    va_start(args, aFormat);
    ret = mChannelBuffer.Log(aComponent, EEBFLogSeverityError, aFormat, args);
    va_end(args);

    return ret;
}

ostream& CEBFLogger::Error(const char* aComponent) {
    return Stream(aComponent, EEBFLogSeverityError);
}

EEBFResult CEBFLogger::LogPanic(char const* aComponent, char const* aFormat,
                                ...) {
    EEBFResult ret = EEBFResOk;
    va_list args;

    va_start(args, aFormat);
    ret = mChannelBuffer.Log(aComponent, EEBFLogSeverityPanic, aFormat, args);
    va_end(args);

    return ret;
}

ostream& CEBFLogger::Panic(const char* aComponent) {
    return Stream(aComponent, EEBFLogSeverityPanic);
}

EEBFResult CEBFLogger::init() {

#ifdef EBF_LOG_LEVEL_ENUM
    SetComponentSeverity(EBF_COMPONENT_NAME, EBF_LOG_LEVEL_ENUM);
#endif

    return EEBFResOk;
}

string CEBFLogHelper::Prefix(char const* aComponent,
                             EEBFLogSeverity aSeverity) {
    auto now = chrono::system_clock::now();
    auto tt = chrono::system_clock::to_time_t(now);
    auto ms =
        chrono::duration_cast<chrono::milliseconds>(now.time_since_epoch()) %
        1000;
    uint32_t offset = 0;
    string ret(PREFIX_LEN, 0x20);
    tm localTm = {};
#if defined(_WIN32) || defined(_WIN64)
    localtime_s(&localTm, &tt);
#elif defined(__unix__)
    localtime_r(&tt, &localTm);
#endif

    /* Add timestamp w/ '\0' */
    strftime(&ret[offset], DATA_LEN + 1 + TIME_LEN + 1, "%d:%m:%Y %H:%M:%S",
             &localTm);
    offset += DATA_LEN + 1 + TIME_LEN;

    // Add milliseconds
    /* Include space for the colon, all digits, and the terminating null. */
    snprintf(&ret[offset], MS_LEN + 2, ":%03d",
             static_cast<unsigned int>(ms.count()));
    offset += MS_LEN + 1;
    ret[offset++] = 0x20;

    /* Add severity */
    ret[offset++] = '[';
    switch (aSeverity) {
        case EEBFLogSeverityTrace:
            ret[offset] = 'T';
            break;

        case EEBFLogSeverityDebug:
            ret[offset] = 'D';
            break;

        case EEBFLogSeverityInfo:
            ret[offset] = 'I';
            break;

        case EEBFLogSeverityWarning:
            ret[offset] = 'W';
            break;

        case EEBFLogSeverityError:
            ret[offset] = 'E';
            break;

        case EEBFLogSeverityPanic:
            ret[offset] = 'P';
            break;

        default:
            ret[offset] = 'U';
            break;
    }
    offset++;
    ret[offset++] = ']';
    ret[offset++] = ' ';

    /* Add component */
    snprintf(&ret[offset], COMPONENT_LEN + 1, "%-" STR(COMPONENT_LEN) "s",
             aComponent);
    offset += COMPONENT_LEN;
    /* Add suffix */
    ret[offset++] = ':';
    ret[offset++] = 0x20;

    return ret;
}

string CEBFLogHelper::CleanupLogStr(const std::string& aStr) {
    string ret(aStr);
    list<pair<string, string>> toReplace{
        {"virtual ", ""},
        {"static ", ""},
        {"int ", ""},
        {"uint8_t ", ""},
        {"uint16_t ", ""},
        {"uint32_t ", ""},
        {"uint64_t ", ""},
        {"int8_t ", ""},
        {"int16_t ", ""},
        {"int32_t ", ""},
        {"int64_t ", ""},
        {"bool ", ""},
        {"EEBFResult ", ""},
        {"IEBFramework* ", ""},
        {"const IEBFramework* ", ""},
        {"IEBFEventConsumer* ", ""},
        {"const IEBFEventConsumer* ", ""},
        {"std::shared_ptr<IEBFEvent> ", ""},
        {"std::__cxx11::list<IEBFEventConsumer*>::const_iterator ", ""},
        {"(const IEBFEventConsumer*)", "()"},
        {"(std::shared_ptr<IEBFEvent>", "()"},
        {"(const std::chrono::_V2::steady_clock::time_point&) const", "()"},
        {"(const std::chrono::_V2::steady_clock::time_point&)", "()"},
        {"(uint32_t, const std::chrono::_V2::steady_clock::time_point&)", "()"},
        {"void ", ""},
        {"ebf::", ""}};

    for (const auto& replace : toReplace) {
        auto found = ret.find(replace.first);

        while (found != string::npos) {
            auto findMeLength = replace.first.length();

            ret.replace(found, findMeLength, replace.second);
            found = ret.find(replace.first);
        }
    }

    return ret;
}

}  // namespace ebf
