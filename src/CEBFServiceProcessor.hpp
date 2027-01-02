/*****************************************************************************
 * CEBFServiceProcessor.hpp - EBF Service Processor classes declaration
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

#ifndef CEBFSERVICEPROCESSOR_H
#define CEBFSERVICEPROCESSOR_H

#include <memory>
#include <string>

#include "CEBFServiceEvent.hpp"
#include "CEBFShutdown.hpp"
#include "IEBFServiceProcessor.hpp"

namespace ebf {

class CEBFServiceProcessor : public IEBFServiceProcessor {
public:
    explicit CEBFServiceProcessor(IEBFrameworkInternal& aParent);
    virtual ~CEBFServiceProcessor();

    EEBFResult RegisterShutdownParticipant(
        IEBFShutdownParticipant* aParticipant) override;
    EEBFResult RegisterShutdownThread(
        const NativeThreadHandle& aThread) override;
    void UnregisterShutdownThread(NativeThreadHandle aThread) override;
    bool IsCurrentThreadRegistered() const override;
    bool HasShutdownParticipants() const override;

    EEBFResult Shutdown(uint32_t aPolicy) override;
    EEBFShutdownState ShutdownState() const override;
    uint32_t ShutdownPolicy() const override;

    void HandleEvent(const CEBFServiceEvent&);

protected:
    EEBFResult init() override;

protected:
    CEBFShutdown mShutdown;
    std::unique_ptr<IEBFServiceEventConsumer> mServiceEventConsumer;
    static const char* strServiceEvent(EEBFServiceEvent aEvent);
};

}  // namespace ebf

#endif /* CEBFSERVICEPROCESSOR_H */
