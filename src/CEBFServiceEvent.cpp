/*****************************************************************************
 * CEBFServiceEvent.cpp - EBF internal service events implementation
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

#include "CEBFLogger.hpp"
#include "CEBFServiceEvent.hpp"
#include "IEBFramework.hpp"

const char* CEBFServiceEventConsumer::StrEEBFServiceEvent[] = {
    "EEBFServiceEventCmdNope",   "EEBFServiceEventCmdPause",
    "EEBFServiceEventCmdResume", "EEBFServiceEventCmdExit",
    "EEBFServiceEventThreadRun", "EEBFServiceEventThreadFree",
    "EEBFServiceEventMax"};

CEBFServiceEventConsumer::CEBFServiceEventConsumer(IEBFramework& aParent)
    : mEBF(aParent) {
    static_assert(
        sizeof(StrEEBFServiceEvent) / sizeof(StrEEBFServiceEvent[0]) ==
            EEBFServiceEventMax + 1,
        "StrEEBFServiceEvent & EEBFServiceEvent size mismatch");
    EBF_TRACE_FUNC();
}

CEBFServiceEventConsumer::~CEBFServiceEventConsumer() {
    EBF_TRACE_FUNC();
}

void CEBFServiceEventConsumer::HandleEvent(const CEBFServiceEvent& aEvent) {
    switch (aEvent.Data()) {
        case EEBFServiceEventCmdNope:
        case EEBFServiceEventCmdPause:
        case EEBFServiceEventCmdResume:
        case EEBFServiceEventThreadRun:
        case EEBFServiceEventThreadFree:
            EBF_LOG_INFO("Command received: %s",
                         StrEEBFServiceEvent[(int)aEvent.Data()]);
            break;

        case EEBFServiceEventCmdExit:
            EBF_LOG_INFO("Command received: %s",
                         StrEEBFServiceEvent[(int)aEvent.Data()]);
            mEBF.Abort();
            break;

        case EEBFServiceEventMax:
            EBF_LOG_WARNING("Command received: %s",
                            StrEEBFServiceEvent[(int)aEvent.Data()]);
            break;

        default:
            EBF_LOG_ERROR("Command received: %d", (int)aEvent.Data());
            break;
    }
}
