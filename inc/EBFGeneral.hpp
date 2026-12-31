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
#include <cassert>
#include <memory>

namespace ebf {

#define EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN 0
#define EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN 1
#define EBF_MAINLOOP_TIMEOUT_INFINITE UINT32_MAX
#define EBF_TIMER_REPEAT_INFINITY -1
#define EBF_NO_WATCHDOG 0

/*
 * Shutdown policy flags.
 *
 * Individual flags describe one shutdown action. Aggregate policies below
 * combine the individual flags into progressively stricter policy levels.
 */
#define EBF_SF_NONE 0u

#define EBF_SF_CANCEL_PENDING_ASYNC_TASK (1u << 0)
#define EBF_SF_CANCEL_RUNNING_ASYNC_TASK (1u << 2)
#define EBF_SF_CANCEL_RUN_THREAD (1u << 3)
#define EBF_SF_DETACH_CANCELLED_ASYNC_TASK (1u << 6)
#define EBF_SF_DETACH_CANCELLED_RUN (1u << 7)
#define EBF_SF_KILL_CANCELLED_ASYNC_TASK (1u << 8)
#define EBF_SF_KILL_CANCELLED_RUN (1u << 9)

/* Aggregate policy levels. Use bitwise OR; policy masks are not ordinal values.
 */
#define EBF_SF_CANCEL_PENDING EBF_SF_CANCEL_PENDING_ASYNC_TASK
#define EBF_SF_CANCEL_RUNNING                                   \
    (EBF_SF_CANCEL_PENDING | EBF_SF_CANCEL_RUNNING_ASYNC_TASK | \
     EBF_SF_CANCEL_RUN_THREAD)
#define EBF_SF_DETACH_CANCELLED                                   \
    (EBF_SF_CANCEL_RUNNING | EBF_SF_DETACH_CANCELLED_ASYNC_TASK | \
     EBF_SF_DETACH_CANCELLED_RUN)
#define EBF_SF_KILL_CANCELLED                                   \
    (EBF_SF_CANCEL_RUNNING | EBF_SF_KILL_CANCELLED_ASYNC_TASK | \
     EBF_SF_KILL_CANCELLED_RUN)

enum EEBFShutdownState {
    EEBFShutdownStateNone = 0,
    EEBFShutdownStatePrepare,
    EEBFShutdownStateStarted,
    EEBFShutdownStateWaitForCompletion,
    EEBFShutdownStateCompleted,
    EEBFShutdownStateMax
};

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

/*
 * Keep these lookup tables in the public header with internal linkage.
 * They are small immutable name tables and must be usable by applications
 * linking against the EBF DLL without requiring exported data symbols.
 */
static char const* const StrEEBFResult[] = {
    "EEBFResOk",           "EEBFResNotSupported", "EEBFResIOError",
    "EEBFResNetError",     "EEBFResBusy",         "EEBFResTimeout",
    "EEBFResInvalidState", "EEBFResInvalidArgument",
    "EEBFResNoMemory",     "EEBFResAccess",       "EEBFResNoEntity",
    "EEBFResAlreadyExists","EEBFResPending",      "EEBFResFatal",
    "EEBFResLowPriority",  "EEBFResUnknown",      "EEBFResMax"};

static char const* const StrEEBFTaskPriority[] = {
    "EEBFTaskPriImmediately", "EEBFTaskPriHigh", "EEBFTaskPriNormal",
    "EEBFTaskPriLow", "EEBFTaskPriIfPossible", "EEBFTaskPriMax"};
extern char const* EBF_COMPONENT_NAME;

}  // namespace ebf

#endif /* EBFWGENERAL_HPP_ */
