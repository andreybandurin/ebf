/******************************************************************************
 * IEBFShutdown.hpp - Coordinated shutdown interface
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

#ifndef IEBFSHUTDOWN_HPP_
#define IEBFSHUTDOWN_HPP_

#include <map>

#include "CEBFPlatformDependent.hpp"
#include "IEBFShutdownParticipant.hpp"

namespace ebf {

/*
 * Describes the result of coordinating shutdown for one participant.
 *
 * The participant pointer is non-owning and becomes null after its
 * FinalizeShutdown() callback has been invoked.
 */
struct CEBFShutdownParticipantInfo {
    IEBFShutdownParticipant* mParticipant = nullptr;
    EEBFResult mPrepareResult = EEBFResPending;
    EEBFResult mStartResult = EEBFResPending;
    EEBFResult mWaitResult = EEBFResPending;
    EEBFResult mFinalizeResult = EEBFResPending;
};

/*
 * Public contract of the shutdown coordinator.
 *
 * Keeping this interface separate from CEBFShutdown allows the coordinator
 * implementation to evolve or be replaced without coupling its clients to
 * the concrete implementation.
 */
class IEBFShutdown {
public:
    typedef std::map<IEBFShutdownParticipant*, CEBFShutdownParticipantInfo>
        TParticipantResults;

    IEBFShutdown() = default;
    IEBFShutdown(const IEBFShutdown&) = delete;
    IEBFShutdown(IEBFShutdown&&) = delete;
    IEBFShutdown& operator=(const IEBFShutdown&) = delete;
    IEBFShutdown& operator=(IEBFShutdown&&) = delete;
    virtual ~IEBFShutdown() = default;

    virtual EEBFResult RegisterShutdownParticipant(
        IEBFShutdownParticipant* aParticipant) = 0;
    virtual EEBFResult RegisterShutdownThread(
        const NativeThreadHandle& aThread) = 0;
    virtual void UnregisterShutdownThread(NativeThreadHandle aThread) = 0;
    virtual bool IsCurrentThreadRegistered() const = 0;
    virtual EEBFResult Shutdown(uint32_t aPolicy) = 0;

    virtual EEBFShutdownState State() const = 0;
    virtual uint32_t Policy() const = 0;
    virtual TParticipantResults ParticipantResults() const = 0;
};

}  // namespace ebf

#endif /* IEBFSHUTDOWN_HPP_ */
