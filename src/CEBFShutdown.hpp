/*****************************************************************************
 * CEBFShutdown.hpp - Coordinated shutdown implementation
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#ifndef CEBFSHUTDOWN_HPP_
#define CEBFSHUTDOWN_HPP_

#include <atomic>
#include <condition_variable>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "IEBFShutdownParticipant.hpp"

namespace ebf {

class IEBFFrameworkInternal;

/*
 * Coordinates shutdown of non-owning participants.
 *
 * Participant lifetime is controlled by its owner. An owner must keep a
 * participant alive while this coordinator is executing its callbacks.
 */
class CEBFShutdown {
public:
    struct CEBFShutdownParticipantInfo {
        IEBFShutdownParticipant* mParticipant = nullptr;
        EEBFResult mPrepareResult = EEBFResPending;
        EEBFResult mStartResult = EEBFResPending;
        EEBFResult mWaitResult = EEBFResPending;
        EEBFResult mFinalizeResult = EEBFResPending;
    };

    explicit CEBFShutdown(IEBFFrameworkInternal& aEBF);
    virtual ~CEBFShutdown();

    CEBFShutdown(const CEBFShutdown&) = delete;
    CEBFShutdown(CEBFShutdown&&) = delete;
    CEBFShutdown& operator=(const CEBFShutdown&) = delete;
    CEBFShutdown& operator=(CEBFShutdown&&) = delete;

    EEBFResult RegisterShutdownParticipant(
        IEBFShutdownParticipant* aParticipant);
    EEBFResult Shutdown(uint32_t aPolicy);

    EEBFShutdownState State() const;
    uint32_t Policy() const;
    std::map<IEBFShutdownParticipant*, CEBFShutdownParticipantInfo>
    ParticipantResults() const;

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

    /* One lazy worker owns execution of all shutdown phases. */
    IEBFFrameworkInternal& mEBF;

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
