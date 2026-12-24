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
#include "IEBFFrameworkInternal.hpp"

namespace ebf {

const char* CServiceProcessor::StrEEBFServiceEvent[] = {
    "EEBFServiceEventCmdNope",   "EEBFServiceEventCmdPause",
    "EEBFServiceEventCmdResume", "EEBFServiceEventCmdExit",
    "EEBFServiceEventThreadRun", "EEBFServiceEventThreadFree",
    "EEBFServiceEventMax"};

class CServiceEventConsumerAdapter : public IEBFServiceEventConsumer {
public:
    explicit CServiceEventConsumerAdapter(CServiceProcessor& aProcessor)
        : mProcessor(aProcessor) {}

    void HandleEvent(const CEBFServiceEvent& aEvent) override {
        mProcessor.HandleEvent(aEvent);
    }

private:
    CServiceProcessor& mProcessor;
};

CServiceProcessor::CServiceProcessor(IEBFFrameworkInternal& aParent)
    : IEBFServiceProcessor(aParent)
    , mShutdown(aParent)
    , mServiceEventConsumer(new CServiceEventConsumerAdapter(*this)) {
    static_assert(
        sizeof(StrEEBFServiceEvent) / sizeof(StrEEBFServiceEvent[0]) ==
            EEBFServiceEventMax + 1,
        "StrEEBFServiceEvent & EEBFServiceEvent size mismatch");
    EBF_TRACE_FUNC();
}

CServiceProcessor::~CServiceProcessor() {
    EBF_TRACE_FUNC();

    /* Stop receiving service events before the processor is destroyed. */
    mEBF.UnsubscribeConsumer(mServiceEventConsumer.get());
}

EEBFResult CServiceProcessor::Init() {
    EEBFResult ret = mEBF.SubscribeConsumer(mServiceEventConsumer.get());
    return ret;
}

EEBFResult CServiceProcessor::RegisterShutdownParticipant(
    IEBFShutdownParticipant* aParticipant) {
    return mShutdown.RegisterShutdownParticipant(aParticipant);
}

EEBFResult CServiceProcessor::RegisterShutdownThread(
    NativeThreadHandle& aThread) {
    return mShutdown.RegisterShutdownThread(aThread);
}

void CServiceProcessor::UnregisterShutdownThread(NativeThreadHandle aThread) {
    mShutdown.UnregisterShutdownThread(aThread);
}

bool CServiceProcessor::IsCurrentThreadRegistered() const {
    return mShutdown.IsCurrentThreadRegistered();
}

bool CServiceProcessor::HasShutdownParticipants() const {
    return !mShutdown.ParticipantResults().empty();
}

EEBFResult CServiceProcessor::Shutdown(uint32_t aPolicy) {
    return mShutdown.Shutdown(aPolicy);
}

EEBFShutdownState CServiceProcessor::ShutdownState() const {
    return mShutdown.State();
}

uint32_t CServiceProcessor::ShutdownPolicy() const {
    return mShutdown.Policy();
}

void CServiceProcessor::HandleEvent(const CEBFServiceEvent& aEvent) {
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

IEBFFrameworkInternal& CServiceProcessor::EBF() const {
    return mEBF;
}

}  // namespace ebf
