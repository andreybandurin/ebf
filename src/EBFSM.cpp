/*
 * IEBFSMBase.cpp
 *
 *  Created on: May 20, 2017
 *      Author: ABandurin-ST
 */

#include "IEBFLogger.hpp"
#include "sm/TEBFSM.hpp"

void IEBFSM::onTrigger(char const* aTrigger, IEBFSMArgs const& aArgs) {
    CEBFSMState* oldState(mState);

    for (uint32_t i = 0; i < mTriggerVector.size(); ++i) {

        if (*mTriggerVector[i] == aTrigger &&
            *mTriggerVector[i]->From() == *mState) {

            if (mTriggerVector[i]->From() != mTriggerVector[i]->To()) {

                mTriggerVector[i]->From()->Exit();
                mState = nullptr;

                if (mTriggerVector[i]->Action()) {
                    mTriggerVector[i]->Action()->Perform(aArgs);
                }

                mTriggerVector[i]->To()->Enter();
                mState = mTriggerVector[i]->To();
            } else {
                if (mTriggerVector[i]->Action()) {
                    mTriggerVector[i]->Action()->Perform(aArgs);
                }
            }

            break;
        }
    }

    mFramework.Logger().LogDebug(
        EBF_COMPONENT, "IEBFSM:%s, SM: %s, trigger: %s, state: %s => %s",
        __FUNCTION__, (Name()) ? Name() : "NULL",
        (aTrigger) ? aTrigger : "NULL", (oldState) ? oldState->Name() : "NULL",
        (mState) ? mState->Name() : "NULL");
}

CEBFSMTimer::CEBFSMTimer(char const* aName, IEBFSM& aSM, uint32_t aTimeout,
                         EEBFSMTimerType aTimerType,
                         EEBFSMTimerActionType aActionType)
    : IEBFSMItem(EEBFSMItemTimer, aName),
      mSM(aSM),
      mTimeout(aTimeout),
      mTimerType(aTimerType),
      mActionType(aActionType) {
    IEBFTimerEventConsumer::Subscribe(mSM.mFramework, this);
}

CEBFSMTimer::~CEBFSMTimer() {
    IEBFTimerEventConsumer::Unsubscribe(mSM.mFramework, this);
}

void CEBFSMTimer::HandleEvent(CEBFTimerEvent const&) {
    mSM.onTrigger(Name(), IEBFSMArgs());
}

void CEBFSMTimer::OnAction() {
    if (EEBFSMTimerActionStart == mActionType) {
        mSM.mFramework.StartTimer(mTimerType, 1, this);
    } else if (EEBFSMTimerActionStop == mActionType) {
        mSM.mFramework.StopTimer(this);
    }
}
