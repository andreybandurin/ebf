/*****************************************************************************
 * CEBFServiceEvent.hpp - EBF Internal service events classes declaration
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

#ifndef CEBFSERVICEEVENT_H
#define CEBFSERVICEEVENT_H

#include <memory>
#include <string>

#include "CEBFShutdown.hpp"
#include "IEBFServiceProcessor.hpp"
#include "IEBFShutdownIFace.hpp"
#include "TEBFEvent.hpp"

namespace ebf {

enum EEBFServiceEvent : unsigned {
    EEBFServiceEventCmdNope = 0,
    EEBFServiceEventCmdPause,
    EEBFServiceEventCmdResume,
    EEBFServiceEventCmdExit,
    EEBFServiceEventThreadRun,
    EEBFServiceEventThreadFree,
    EEBFServiceEventMax
};

EBF_DECLARE_DATA_EVENT(CEBFServiceEvent, IEBFServiceEventConsumer,
                       EEBFServiceEvent)

class CServiceProcessor : public IEBFServiceProcessor,
                          public IEBFShutdownIFace {
public:
    explicit CServiceProcessor(IEBFFrameworkInternal& aParent);
    virtual ~CServiceProcessor();

    EEBFResult Init() override;
    EEBFResult RegisterShutdownParticipant(
        IEBFShutdownParticipant* aParticipant) override;
    EEBFResult RegisterShutdownThread(NativeThreadHandle& aThread) override;
    void UnregisterShutdownThread(NativeThreadHandle aThread) override;
    bool IsCurrentThreadRegistered() const override;
    bool HasShutdownParticipants() const override;

    EEBFResult Shutdown(uint32_t aPolicy) override;
    EEBFShutdownState ShutdownState() const override;
    uint32_t ShutdownPolicy() const override;

    void HandleEvent(const CEBFServiceEvent&);

protected:
    IEBFFrameworkInternal& EBF() const override;

    CEBFShutdown mShutdown;
    std::unique_ptr<IEBFServiceEventConsumer> mServiceEventConsumer;
    static const char* StrEEBFServiceEvent[];
};

}  // namespace ebf

#endif /* CEBFSERVICEEVENT_H */
