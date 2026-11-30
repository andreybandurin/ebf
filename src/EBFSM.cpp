<<<<<<< HEAD
/*
 * IEBFSMBase.cpp
 *
 *  Created on: May 20, 2017
 *      Author: ABandurin-ST
 */
=======
/*****************************************************************************
 * CEBFSM.cpp - EBF State Machine implementation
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

>>>>>>> 6f5a95d (Initial creation)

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
