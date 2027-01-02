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
#include "CEBFServiceProcessor.hpp"
#include "IEBFrameworkInternal.hpp"

namespace ebf {

const char* CEBFServiceProcessor::strServiceEvent(EEBFServiceEvent aEvent) {
    static const char* const names[] = {
        "EEBFServiceEventCmdNope",   "EEBFServiceEventCmdPause",
        "EEBFServiceEventCmdResume", "EEBFServiceEventCmdExit",
        "EEBFServiceEventThreadRun", "EEBFServiceEventThreadFree",
        "EEBFServiceEventMax"};
    static_assert(sizeof(names) / sizeof(names[0]) == EEBFServiceEventMax + 1,
                  "EEBFServiceEvent name table size mismatch");
    const int index = static_cast<int>(aEvent);
    return (index >= 0 && index <= static_cast<int>(EEBFServiceEventMax))
               ? names[index]
               : names[EEBFServiceEventMax];
}

class CServiceEventConsumerAdapter : public IEBFServiceEventConsumer {
public:
    explicit CServiceEventConsumerAdapter(CEBFServiceProcessor& aProcessor)
        : mProcessor(aProcessor) {}

    void HandleEvent(const CEBFServiceEvent& aEvent) override {
        mProcessor.HandleEvent(aEvent);
    }

private:
    CEBFServiceProcessor& mProcessor;
};

IEBFServiceProcessor* IEBFServiceProcessor::Create(IEBFrameworkInternal& aEBF) {
    IEBFServiceProcessor* ret = nullptr;

    try {
        ret = new CEBFServiceProcessor(aEBF);
        if (ret) {
            auto res = ret->init();

            if (res != EEBFResOk) {
                delete ret;
                ret = nullptr;
            } else {
                LOG_DEBUG_NA(aEBF, EBF_COMPONENT_NAME,
                             "Service Processor created successfully");
            }
        }
    } catch (...) {
        delete ret;
        ret = nullptr;
    }

    return ret;
}

CEBFServiceProcessor::CEBFServiceProcessor(IEBFrameworkInternal& aParent)
    : IEBFServiceProcessor(aParent)
    , mShutdown(aParent)
    , mServiceEventConsumer(new CServiceEventConsumerAdapter(*this)) {
    EBF_TRACE_FUNC();
}

CEBFServiceProcessor::~CEBFServiceProcessor() {
    EBF_TRACE_FUNC();

    /* Stop receiving service events before the processor is destroyed. */
    mEBF.UnsubscribeConsumer(mServiceEventConsumer.get());
}

EEBFResult CEBFServiceProcessor::init() {
    EEBFResult ret = mEBF.SubscribeConsumer(mServiceEventConsumer.get());
    return ret;
}

EEBFResult CEBFServiceProcessor::RegisterShutdownParticipant(
    IEBFShutdownParticipant* aParticipant) {
    return mShutdown.RegisterShutdownParticipant(aParticipant);
}

EEBFResult CEBFServiceProcessor::RegisterShutdownThread(
    const NativeThreadHandle& aThread) {
    return mShutdown.RegisterShutdownThread(aThread);
}

void CEBFServiceProcessor::UnregisterShutdownThread(
    NativeThreadHandle aThread) {
    mShutdown.UnregisterShutdownThread(aThread);
}

bool CEBFServiceProcessor::IsCurrentThreadRegistered() const {
    return mShutdown.IsCurrentThreadRegistered();
}

bool CEBFServiceProcessor::HasShutdownParticipants() const {
    return !mShutdown.ParticipantResults().empty();
}

EEBFResult CEBFServiceProcessor::Shutdown(uint32_t aPolicy) {
    return mShutdown.Shutdown(aPolicy);
}

EEBFShutdownState CEBFServiceProcessor::ShutdownState() const {
    return mShutdown.State();
}

uint32_t CEBFServiceProcessor::ShutdownPolicy() const {
    return mShutdown.Policy();
}

void CEBFServiceProcessor::HandleEvent(const CEBFServiceEvent& aEvent) {
    switch (aEvent.Data()) {
        case EEBFServiceEventCmdNope:
        case EEBFServiceEventCmdPause:
        case EEBFServiceEventCmdResume:
        case EEBFServiceEventThreadRun:
        case EEBFServiceEventThreadFree:
            EBF_LOG_INFO("Command received: %s",
                         strServiceEvent(aEvent.Data()));
            break;

        case EEBFServiceEventCmdExit:
            EBF_LOG_INFO("Command received: %s",
                         strServiceEvent(aEvent.Data()));
            mEBF.Abort();
            break;

        case EEBFServiceEventMax:
            EBF_LOG_WARNING("Command received: %s",
                            strServiceEvent(aEvent.Data()));
            break;

        default:
            EBF_LOG_ERROR("Command received: %d", (int)aEvent.Data());
            break;
    }
}

}  // namespace ebf
