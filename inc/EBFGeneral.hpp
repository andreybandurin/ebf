/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#ifndef EBFWGENERAL_HPP_
#define EBFWGENERAL_HPP_

#include <stdint.h>
#include <unistd.h>
#include <cassert>
#include <memory>

const uint32_t EBF_MAINLOOP_PROCESS_ALL_THEN_RETURN = 0;
const uint32_t EBF_MAINLOOP_PROCESS_ONE_THEN_RETURN = 1;
const uint32_t EBF_MAINLOOP_TIMEOUT_INFINITE = UINT32_MAX;

const uint32_t EBF_NO_WATCHDOG = 0;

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
    EEBFResFatal,
    EEBFResUnknown,
    EEBFResMax
};

enum EEBFLogSeverity {
    EEBFLogSeverityDebug = 0,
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
    UIEBFLogChannelCustomOffset = 0x100
};

extern char const* StrEEBFResult[];
extern char const* EBF_COMPONENT;

#endif /* EBFWGENERAL_HPP_ */
