/******************************************************************************
 * CEBFShutdown.hpp - Coordinated shutdown implementation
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

#ifndef CEBFSHUTDOWN_HPP_
#define CEBFSHUTDOWN_HPP_

#include <atomic>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "IEBFShutdown.hpp"

namespace ebf {

class IEBFrameworkInternal;

/*
 * Coordinates shutdown of non-owning participants.
 *
 * Participant lifetime is controlled by its owner. An owner must keep a
 * participant alive while this coordinator is executing its callbacks.
 */
class CEBFShutdown : public IEBFShutdown {
public:
    typedef ebf::CEBFShutdownParticipantInfo CEBFShutdownParticipantInfo;

    explicit CEBFShutdown(IEBFrameworkInternal& aEBF);
    ~CEBFShutdown() override;

    CEBFShutdown(const CEBFShutdown&) = delete;
    CEBFShutdown(CEBFShutdown&&) = delete;
    CEBFShutdown& operator=(const CEBFShutdown&) = delete;
    CEBFShutdown& operator=(CEBFShutdown&&) = delete;

    EEBFResult RegisterShutdownParticipant(
        IEBFShutdownParticipant* aParticipant) override;
    EEBFResult RegisterShutdownThread(
        const NativeThreadHandle& aThread) override;
    void UnregisterShutdownThread(NativeThreadHandle aThread) override;
    bool IsCurrentThreadRegistered() const override;
    EEBFResult Shutdown(uint32_t aPolicy) override;

    EEBFShutdownState State() const override;
    uint32_t Policy() const override;
    std::map<IEBFShutdownParticipant*, CEBFShutdownParticipantInfo>
    ParticipantResults() const override;

protected:
    /*
     * A derived coordinator may define additional policy combinations.
     * The default implementation rejects conflicting terminal actions.
     */
    virtual EEBFResult validatePolicy(uint32_t aPolicy) const;

    /*
     * A derived coordinator may customize which policy changes are allowed.
     * The default implementation permits monotonic escalation only.
     */
    virtual bool isPolicyEscalationAllowed(uint32_t aCurrentPolicy,
                                           uint32_t aNewPolicy) const;

    /*
     * The default coordinator continues with other participants after errors.
     * A specialized coordinator may stop the sequence when its own semantics
     * require it.
     */
    virtual bool shouldContinueAfterError(EEBFResult aResult) const;

private:
    typedef CEBFShutdownParticipantInfo TParticipantInfo;
    typedef std::map<IEBFShutdownParticipant*, TParticipantInfo>
        TParticipantMap;

    void coordinatorLoop();
    EEBFResult executeShutdown();
    EEBFResult runSynchronousPhase(EEBFShutdownState aState);
    EEBFResult runWaitPhase();
    EEBFResult invokeWithRetry(IEBFShutdownParticipant* aParticipant,
                               EEBFShutdownState aState);
    void savePhaseResult(IEBFShutdownParticipant* aParticipant,
                         EEBFShutdownState aState, EEBFResult aResult);
    void notifyPolicyChange(uint32_t aPolicy);
    EEBFResult normalizeResult(EEBFResult aResult) const;
    EEBFResult mergeResult(EEBFResult aCurrent, EEBFResult aNext) const;

    /* Protects the participant map and registration order. */
    mutable std::mutex mRegistryMtx;
    TParticipantMap mParticipants;
    std::vector<IEBFShutdownParticipant*> mParticipantOrder;

    /* Owned native handles identify Run and AsyncTask worker threads. */
    mutable std::mutex mThreadRegistryMtx;
    std::vector<NativeThreadHandle> mThreadRegistry;

    /* One lazy worker owns execution of all shutdown phases. */
    IEBFrameworkInternal& mEBF;

    /* Protects the active policy; independent of the execution lock so a
     * running shutdown can be escalated while it waits for participants. */
    mutable std::mutex mPolicyMtx;
    uint32_t mPolicy;
    std::atomic<EEBFShutdownState> mState;

    mutable std::mutex mCoordinatorMtx;
    std::condition_variable mCoordinatorCnd;
    std::condition_variable mCompletionCnd;
    std::thread mCoordinatorThread;
    bool mCoordinatorStarted;
    bool mRequestPending;
    bool mCoordinatorExit;
    std::atomic<EEBFResult> mShutdownResult;
};

}  // namespace ebf

#endif /* CEBFSHUTDOWN_HPP_ */
