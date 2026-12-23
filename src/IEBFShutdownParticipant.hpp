/******************************************************************************
 * IEBFShutdownParticipant.hpp - Shutdown participant interface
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
 ******************************************************************************/

#ifndef IEBFSHUTDOWNPARTICIPANT_HPP_
#define IEBFSHUTDOWNPARTICIPANT_HPP_

#include <stdint.h>
#include <memory>

#include "CEBFShutdownWaitContext.hpp"
#include "EBFGeneral.hpp"

namespace ebf {

/*
 * A component implements this interface as a secondary base class when it
 * participates in its parent's coordinated shutdown.
 *
 * Object lifetime is owned by the component/application. The shutdown
 * coordinator stores a non-owning pointer and the participant must remain
 * alive while the coordinator invokes its methods.
 */
class IEBFShutdownParticipant {
public:
    IEBFShutdownParticipant() = default;
    IEBFShutdownParticipant(const IEBFShutdownParticipant&) = delete;
    IEBFShutdownParticipant(IEBFShutdownParticipant&&) = delete;
    IEBFShutdownParticipant& operator=(const IEBFShutdownParticipant&) = delete;
    IEBFShutdownParticipant& operator=(IEBFShutdownParticipant&&) = delete;
    virtual ~IEBFShutdownParticipant() = default;

    virtual EEBFResult PrepareShutdown(uint32_t aPolicy) = 0;
    virtual EEBFResult StartShutdown() = 0;
    /*
     * Start or register the asynchronous completion wait.
     *
     * EEBFResOk means that the wait was accepted and the participant must
     * eventually publish its final result with aContext->SetResult(). The
     * coordinator starts this operation for every participant before it waits
     * on any completion context. EEBFResNotSupported means that this
     * participant has no asynchronous work to wait for.
     */
    virtual EEBFResult WaitForShutdownComplete(
        std::shared_ptr<CEBFShutdownWaitContext> aContext) = 0;
    virtual EEBFResult FinalizeShutdown() = 0;

    /*
     * Notify a participant that the active shutdown policy has been
     * tightened. Implementations must synchronize this callback with their
     * ongoing shutdown work. Policy changes may arrive while the participant
     * is in any shutdown phase, including while its completion context is
     * being awaited.
     */
    virtual void NotifyOnPolicyChange(uint32_t aNewPolicy) = 0;
};

}  // namespace ebf

#endif /* IEBFSHUTDOWNPARTICIPANT_HPP_ */
