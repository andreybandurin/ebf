/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#include <iostream>

#include "CEBFLogger.hpp"
#include "CEBFServiceEventConsumer.hpp"
#include "IEBFramework.hpp"

const char* CEBFServiceEventConsumer::StrEEBFServiceCommand[] = {
    "EEBFServiceCommandNope", "EEBFServiceCommandExit",
    "EEBFServiceCommandMax"};

CEBFServiceEventConsumer::CEBFServiceEventConsumer(IEBFramework& aParent)
    : mEBF(aParent) {
    static_assert(
        sizeof(StrEEBFServiceCommand) / sizeof(StrEEBFServiceCommand[0]) ==
            EEBFServiceCommandMax + 1,
        "StrEEBFServiceCommand & EEBFServiceCommand size mismatch");
    EBF_TRACE_FUNC();
}

CEBFServiceEventConsumer::~CEBFServiceEventConsumer() {
    EBF_TRACE_FUNC();
}

void CEBFServiceEventConsumer::HandleEvent(const CEBFServiceEvent& aEvent) {
    switch (aEvent.Data()) {
        case EEBFServiceCommandExit:
            EBF_LOG_DEBUG("Command received: %s",
                          StrEEBFServiceCommand[(int)aEvent.Data()]);
            mEBF.Abort();
            break;

        case EEBFServiceCommandNope:
        case EEBFServiceCommandMax:
            EBF_LOG_INFO("Command received: %s",
                         StrEEBFServiceCommand[(int)aEvent.Data()]);
            break;

        default:
            EBF_LOG_WARNING("Command received: %d", (int)aEvent.Data());
            break;
    }
}
