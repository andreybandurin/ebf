/******************************************************************************
 * EBFGeneral.hpp - General types, enums, constnt definition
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

#ifndef EBFWGENERAL_HPP_
#define EBFWGENERAL_HPP_

#include <stdint.h>
#include <unistd.h>
#include <cassert>
#include <memory>

#define EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN 0
#define EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN 1
#define EBF_MAINLOOP_TIMEOUT_INFINITE UINT32_MAX
#define EBF_TIMER_REPEAT_INFINITY -1
#define EBF_NO_WATCHDOG 0

enum EEBFResult {
    EEBFResOk = 0,
    EEBFResNotSupported,
    EEBFResIOError,
    EEBFResNetError,
    EEBFResBusy,
    EEBFResTimeout,
    EEBFResInvalidState,
    EEBFResInvalidArgument,
    EEBFResNoMemory,
    EEBFResAccess,
    EEBFResNoEntity,
    EEBFResAlreadyExists,
    EEBFResPending,
    EEBFResFatal,
    EEBFResLowPriority,
    EEBFResUnknown,
    EEBFResMax
};

enum EEBFLogSeverity {
    EEBFLogSeverityTrace = 0,
    EEBFLogSeverityDebug,
    EEBFLogSeverityInfo,
    EEBFLogSeverityWarning,
    EEBFLogSeverityError,
    EEBFLogSeverityPanic,
    EEBFLogSeverityMax
};

enum EEBFLogChannel : uint32_t {
    EEBFLogChannelDummy = 0,
    EEBFLogChannelConsole,
    EEBFLogChannelUART,
    EEBFLogChannelFile,
    EEBFLogChannelCSVFile,
    EEBFLogChannelMax,
    EEEBFLogChannelCustomOffset = 0x100
};

enum EEBFTaskPriority {
    EEBFTaskPriImmediately = 0,
    EEBFTaskPriHigh,
    EEBFTaskPriNormal,
    EEBFTaskPriLow,
    EEBFTaskPriIfPossible,
    EEBFTaskPriMax
};

extern char const* StrEEBFResult[];
extern char const* StrEEBFTaskPriority[];
extern char const* EBF_COMPONENT;

#endif /* EBFWGENERAL_HPP_ */
