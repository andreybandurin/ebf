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
#include <list>

#include <string.h>
#include <time.h>

#include "CEBFLogChannelUART.hpp"
#include "CEBFLogger.hpp"

using namespace std;

/*
 * Log string format:
 *  'dd:mm:yyyy hh:mm:ss:nnnnnn [S] component : log\n'
*/

#define DATA_LEN 10
#define TIME_LEN 8
#define MS_LEN 6
#define SEVERITY_LEN 3
#define COMPONENT_LEN 10
#define SUFFIX_LEN 1
#define PREFIX_LEN                                                 \
    (DATA_LEN + 1 + TIME_LEN + 1 + MS_LEN + 1 + SEVERITY_LEN + 1 + \
     COMPONENT_LEN + SUFFIX_LEN + 1)
#define STR_(X) #X
#define STR(X) STR_(X)

char const* IEBFLogger::StrEEBFLogChannel[] = {
    "EEBFLogChannelDummy",        "EEBFLogChannelConsole", "EEBFLogChannelUART",
    "EEBFLogChannelFile",         "EEBFLogChannelCSVFile", "EEBFLogChannelMax",
    "EEEBFLogChannelCustomOffset"};
static_assert(sizeof(IEBFLogger::StrEEBFLogChannel) /
                      sizeof(IEBFLogger::StrEEBFLogChannel[0]) ==
                  EEBFLogChannelMax + 2,
              "IEBFLogger::StrEEBFLogChannel & EEBFLogChannel size mismatch");

#define EBF_LOG_COMPONENT_CHECK_MACRO(comp)                             \
    {                                                                   \
        lock_guard<mutex> lockComponentSeverity(mComponentSeverityMtx); \
        (void)lockComponentSeverity;                                    \
                                                                        \
        auto it = mComponentSeverity.find(string(comp); \
        if (it != mComponentSeverity.end()) {                \
            severity = it->second; \
        }                                                               \
    }

#define EBF_LOG_INTERNAL_PARAMS_UNPACK_MACRO(AS, S, F)                      \
    if (S >= AS) {                                                          \
        char buf[LOG_BUFFER_MAX_SIZE] = {0};                                \
        uint32_t offset = CEBFLogHelper::prepareLogStr(aComponent, S, buf); \
        va_list ap;                                                         \
                                                                            \
        va_start(ap, F);                                                    \
        vsnprintf(buf + offset, LOG_BUFFER_MAX_SIZE - offset - 1, F, ap);   \
        va_end(ap);                                                         \
                                                                            \
        offset = strlen(buf);                                               \
        while (offset > 0 && '\n' == buf[offset - 1]) {                     \
            buf[offset--] = 0;                                              \
        }                                                                   \
        buf[offset++] = '\n';                                               \
        ret = logString(buf);                                               \
    }

EEBFResult CEBFLogger::Init() {
    mStream = make_shared<stringstream>();
    return EEBFResOk;
}

EEBFResult CEBFLogger::AddLogChannel(EEBFLogChannel aType) {
    EEBFResult ret = EEBFResNotSupported;

    {
        lock_guard<mutex> lock(mMutex);
        (void)lock;

        switch (aType) {
            case EEBFLogChannelDummy:
                for (auto const& channel : mChannel) {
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
                for (auto const& channel : mChannel) {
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
        LogInfo(EBF_COMPONENT, "%s: log channel %s created", PRETTY_FUNCTION,
                StrEEBFLogChannel[(int)aType]);
    } else {
        LogError(EBF_COMPONENT, "%s: cannot create log channel %s, error: %s!",
                 PRETTY_FUNCTION, StrEEBFLogChannel[(int)aType],
                 StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFLogger::AddLogChannel(EEBFLogChannel aType,
                                     const char* aFilePathname) {
    EEBFResult ret = EEBFResNotSupported;

    {
        lock_guard<mutex> lock(mMutex);
        (void)lock;

        switch (aType) {
            case EEBFLogChannelDummy:
            case EEBFLogChannelConsole:
            case EEBFLogChannelCSVFile:
                ret = EEBFResInvalidArgument;
                break;

            case EEBFLogChannelFile: {
                for (auto const& channel : mChannel) {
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

            case EEBFLogChannelUART:
            case EEBFLogChannelMax:
            default:
                ret = EEBFResNotSupported;
                break;
        }
    }

    if (EEBFResOk == ret) {
        LogInfo(EBF_COMPONENT, "%s: log channel %s created", PRETTY_FUNCTION,
                StrEEBFLogChannel[(int)aType]);
    } else {
        LogError(EBF_COMPONENT, "%s: cannot create log channel %s, error: %s!",
                 PRETTY_FUNCTION, StrEEBFLogChannel[(int)aType],
                 StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFLogger::AddLogChannel(EEBFLogChannel aType,
                                     char const* aFilePathname,
                                     char aSeparator) {
    EEBFResult ret = EEBFResNotSupported;

    {
        lock_guard<mutex> lock(mMutex);
        (void)lock;

        switch (aType) {
            case EEBFLogChannelDummy:
            case EEBFLogChannelConsole:
            case EEBFLogChannelFile:
            case EEBFLogChannelUART:
                ret = EEBFResInvalidArgument;
                break;

            case EEBFLogChannelCSVFile: {
                for (auto const& channel : mChannel) {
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
        LogInfo(EBF_COMPONENT, "%s: log channel %s created, file: %s",
                PRETTY_FUNCTION, StrEEBFLogChannel[(int)aType], aFilePathname);
    } else {
        LogError(EBF_COMPONENT,
                 "%s: cannot create log channel %s, file: %s, error: %s!",
                 PRETTY_FUNCTION, StrEEBFLogChannel[(int)aType], aFilePathname,
                 StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFLogger::AddLogChannel(std::shared_ptr<IEBFLogChannel> aChannel) {
    EEBFResult ret = EEBFResOk;

    if (!aChannel) {
        ret = EEBFResInvalidArgument;
        LogError(EBF_COMPONENT, "%s: empty channel!", PRETTY_FUNCTION);
    } else

    {
        lock_guard<mutex> lock(mMutex);
        (void)lock;

        for (auto const& channel : mChannel) {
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
        LogInfo(EBF_COMPONENT, "%s: log channel %s created", PRETTY_FUNCTION,
                StrEEBFLogChannel[(int)aChannel->Type()]);
    } else if (aChannel) {
        LogError(EBF_COMPONENT, "%s: cannot create log channel %s, error: %s!",
                 PRETTY_FUNCTION, StrEEBFLogChannel[(int)aChannel->Type()],
                 StrEEBFResult[(int)ret]);
    }

    return ret;
}
EEBFResult CEBFLogger::AddLogChannel(EEBFLogChannel aType,
                                     const char* aPortName,
                                     uint32_t aBaudRate) {
    EEBFResult ret = EEBFResNotSupported;

    {
        lock_guard<mutex> lock(mMutex);
        (void)lock;

        switch (aType) {
            case EEBFLogChannelDummy:
            case EEBFLogChannelConsole:
            case EEBFLogChannelFile:
            case EEBFLogChannelCSVFile:
                ret = EEBFResInvalidArgument;
                break;

            case EEBFLogChannelUART: {
                for (auto const& channel : mChannel) {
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
            default:
                ret = EEBFResNotSupported;
                break;
        }
    }

    if (EEBFResOk == ret) {
        LogInfo(EBF_COMPONENT, "%s: log channel %s created", PRETTY_FUNCTION,
                StrEEBFLogChannel[(int)aType]);
    } else {
        LogError(EBF_COMPONENT, "%s: cannot create log channel %s, error: %s!",
                 PRETTY_FUNCTION, StrEEBFLogChannel[(int)aType],
                 StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFLogger::RemoveLogChannel(EEBFLogChannel aType) {
    EEBFResult ret = EEBFResNoEntity;

    switch (aType) {
        case EEBFLogChannelDummy:
        case EEBFLogChannelConsole: {
            lock_guard<mutex> lock(mMutex);
            (void)lock;

            mChannel.remove_if(
                [aType](const shared_ptr<IEBFLogChannel>& channel) {
                    return channel->Type() == aType;
                });
            ret = EEBFResOk;
        } break;

        case EEBFLogChannelFile:
        case EEBFLogChannelCSVFile:
            ret = EEBFResInvalidArgument;
            break;

        case EEBFLogChannelUART:
        case EEBFLogChannelMax:
        default:
            ret = EEBFResNotSupported;
            break;
    }

    if (EEBFResOk == ret) {
        LogInfo(EBF_COMPONENT, "%s: log channel %s removed", PRETTY_FUNCTION,
                StrEEBFLogChannel[(int)aType]);
    } else {
        LogError(EBF_COMPONENT, "%s: cannot remove log channel %s, error: %s!",
                 PRETTY_FUNCTION, StrEEBFLogChannel[(int)aType],
                 StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFLogger::SetComponentSeverity(char const* aComponent,
                                            EEBFLogSeverity aSeverity) {
    EEBFResult ret = EEBFResOk;
#ifdef ENABLE_USE_COMPONENT_LOG_SEVERITY
    lock_guard<mutex> lock(mComponentSeverityMtx);
    (void)lock;

    if (!aComponent && strlen(aComponent) > 0) {
        mComponentSeverity[string(aComponent)] = aSeverity;
    } else {
        ret = EEBFResInvalidArgument;
    }
#endif

    return ret;
}

EEBFResult CEBFLogger::LogDebug(char const* aComponent, char const* aFormat,
                                ...) const {
    EEBFResult ret = EEBFResOk;
    EEBFLogSeverity allowedSeverity(mDefaultSeverity);

    /* Check component log severity */
#ifdef ENABLE_USE_COMPONENT_LOG_SEVERITY
    EBF_LOG_INTERNAL_COMPONENT_CHECK_MACRO(aComponent);
#endif
    /* Bypass EBF logs if disabled */
#ifdef DISABLE_EBF_LOGGING
    allowedSeverity = (strcmp(aComponent, EBF_COMPONENT) == 0)
                          ? EEBFLogSeverityMax
                          : allowedSeverity;
#endif
    EBF_LOG_INTERNAL_PARAMS_UNPACK_MACRO(allowedSeverity, EEBFLogSeverityDebug,
                                         aFormat);

    return ret;
}

EEBFResult CEBFLogger::LogInfo(char const* aComponent, char const* aFormat,
                               ...) const {
    EEBFResult ret = EEBFResOk;
    EEBFLogSeverity allowedSeverity(mDefaultSeverity);

    /* Check component log severity */
#ifdef ENABLE_USE_COMPONENT_LOG_SEVERITY
    EBF_LOG_INTERNAL_COMPONENT_CHECK_MACRO(aComponent);
#endif
    /* Bypass EBF logs if disabled */
#ifdef DISABLE_EBF_LOGGING
    allowedSeverity = (strcmp(aComponent, EBF_COMPONENT) == 0)
                          ? EEBFLogSeverityMax
                          : allowedSeverity;
#endif
    EBF_LOG_INTERNAL_PARAMS_UNPACK_MACRO(allowedSeverity, EEBFLogSeverityInfo,
                                         aFormat);

    return ret;
}

EEBFResult CEBFLogger::LogWarning(char const* aComponent, char const* aFormat,
                                  ...) const {
    EEBFResult ret = EEBFResOk;
    EEBFLogSeverity allowedSeverity(mDefaultSeverity);

    /* Check component log severity */
#ifdef ENABLE_USE_COMPONENT_LOG_SEVERITY
    EBF_LOG_INTERNAL_COMPONENT_CHECK_MACRO(aComponent);
#endif
    /* Bypass EBF logs if disabled */
#ifdef DISABLE_EBF_LOGGING
    allowedSeverity = (strcmp(aComponent, EBF_COMPONENT) == 0)
                          ? EEBFLogSeverityMax
                          : allowedSeverity;
#endif
    EBF_LOG_INTERNAL_PARAMS_UNPACK_MACRO(allowedSeverity,
                                         EEBFLogSeverityWarning, aFormat);

    return ret;
}

EEBFResult CEBFLogger::LogError(char const* aComponent, char const* aFormat,
                                ...) const {
    EEBFResult ret = EEBFResOk;
    EEBFLogSeverity allowedSeverity(mDefaultSeverity);

    /* Check component log severity */
#ifdef ENABLE_USE_COMPONENT_LOG_SEVERITY
    EBF_LOG_INTERNAL_COMPONENT_CHECK_MACRO(aComponent);
#endif
    /* Bypass EBF logs if disabled */
#ifdef DISABLE_EBF_LOGGING
    allowedSeverity = (strcmp(aComponent, EBF_COMPONENT) == 0)
                          ? EEBFLogSeverityMax
                          : allowedSeverity;
#endif
    EBF_LOG_INTERNAL_PARAMS_UNPACK_MACRO(allowedSeverity, EEBFLogSeverityError,
                                         aFormat);

    return ret;
}

EEBFResult CEBFLogger::LogPanic(char const* aComponent, char const* aFormat,
                                ...) const {
    EEBFResult ret = EEBFResOk;
    EEBFLogSeverity allowedSeverity(mDefaultSeverity);

    /* Check component log severity */
#ifdef ENABLE_USE_COMPONENT_LOG_SEVERITY
    EBF_LOG_INTERNAL_COMPONENT_CHECK_MACRO(aComponent);
#endif
    /* Bypass EBF logs if disabled */
#ifdef DISABLE_EBF_LOGGING
    allowedSeverity = (strcmp(aComponent, EBF_COMPONENT) == 0)
                          ? EEBFLogSeverityMax
                          : allowedSeverity;
#endif
    EBF_LOG_INTERNAL_PARAMS_UNPACK_MACRO(allowedSeverity, EEBFLogSeverityPanic,
                                         aFormat);

    return ret;
}

std::ostream& CEBFLogger::LogStream() const {
    return *mStream;
}

EEBFResult CEBFLogger::logString(char const* aStr) const {
    EEBFResult ret = EEBFResOk;

    for (auto& channel : mChannel) {
        if (channel->IsReady()) {
            EEBFResult res = channel->Out(aStr);

            ret = (EEBFResOk == ret) ? res : ret;
        }
    }

    return ret;
}

EEBFResult CEBFLogChannelFile::Init() {
    EEBFResult ret = EEBFResOk;

    if (!mFile->is_open()) {
        mFile->open(mFileName, fstream::out | fstream::app);
        ret = (ios_base::goodbit == mFile->rdstate()) ? EEBFResOk
                                                      : EEBFResIOError;
        mReady = EEBFResOk == ret;
    }

    return ret;
}

EEBFResult CEBFLogChannelFile::Out(char const* aStr) {
    EEBFResult ret = EEBFResOk;

    if (mFile->is_open()) {
        *mFile << aStr << endl;
        mFile->flush();
    }

    return ret;
}

EEBFResult CEBFLogChannelCSVFile::Out(char const* aStr) {
    string str(aStr);
    const uint32_t len = str.length();
    uint32_t offset = 0;
    list<uint32_t> fields{DATA_LEN, TIME_LEN, SEVERITY_LEN, COMPONENT_LEN};

    for (auto l : fields) {
        offset += l;
        if (offset >= len) {
            break;
        }
        str[offset++] = mSeparator;
    }

    return CEBFLogChannelFile::Out(str.c_str());
}

uint32_t CEBFLogHelper::prepareLogStr(char const* aComponent,
                                      EEBFLogSeverity aSeverity, char* aBuf) {
    auto now = chrono::system_clock::now();
    auto tt = chrono::system_clock::to_time_t(now);
    auto* tm = localtime(&tt);
    auto milliseconds =
        chrono::duration_cast<chrono::milliseconds>(now.time_since_epoch()) %
        1000;
    uint32_t offset = 0;

    memset(aBuf, 0, LOG_BUFFER_MAX_SIZE);

    /* Add timestamp w/ '\0' */
    strftime(aBuf + offset, DATA_LEN + 1 + TIME_LEN + 1, "%d:%m:%Y %H:%M:%S",
             tm);
    offset += DATA_LEN + 1 + TIME_LEN;
    // Add milliseconds
    sprintf(aBuf + offset, ":%06ld", static_cast<long>(milliseconds.count()));
    offset += MS_LEN + 1;
    aBuf[offset++] = 0x20;

    /* Add severity */
    aBuf[offset++] = '[';
    switch (aSeverity) {
        case EEBFLogSeverityDebug:
            aBuf[offset] = 'D';
            break;

        case EEBFLogSeverityInfo:
            aBuf[offset] = 'I';
            break;

        case EEBFLogSeverityWarning:
            aBuf[offset] = 'W';
            break;

        case EEBFLogSeverityError:
            aBuf[offset] = 'E';
            break;

        case EEBFLogSeverityPanic:
            aBuf[offset] = 'P';
            break;

        default:
            aBuf[offset] = 'U';
            break;
    }
    offset++;
    aBuf[offset++] = ']';

    /* Add component */
    snprintf(aBuf + offset, COMPONENT_LEN + 1, "%-" STR(COMPONENT_LEN) "s",
             aComponent);
    offset += COMPONENT_LEN;
    /* Add suffix */
    aBuf[offset++] = ':';
    aBuf[offset++] = 0x20;

    return offset;
}
