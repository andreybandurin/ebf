/******************************************************************************
 * CEBFShutdownWaitContext.hpp - Shutdown participant completion context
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

#ifndef CEBFSHUTDOWNWAITCONTEXT_HPP_
#define CEBFSHUTDOWNWAITCONTEXT_HPP_

#include <condition_variable>
#include <mutex>

#include "EBFGeneral.hpp"

namespace ebf {

/*
 * Shared completion state passed to a shutdown participant.
 *
 * A participant publishes completion through SetResult(). The method owns
 * the locking and notification, while the coordinator waits for mResult to
 * leave EEBFResPending. The predicate also protects against spurious wakeups,
 * so no separate completion flag is required.
 */
class CEBFShutdownWaitContext {
public:
    /*
     * Publish the completion result exactly once. EEBFResPending is reserved
     * as the initial "not completed" value and cannot be published as a final
     * result. A second completion attempt is reported instead of overwriting
     * the first result.
     */
    EEBFResult SetResult(EEBFResult aResult) {
        EEBFResult ret = EEBFResOk;

        if (aResult == EEBFResPending) {
            ret = EEBFResInvalidArgument;
        } else {
            {
                std::lock_guard<std::mutex> lock(mMtx);
                (void)lock;

                if (mResult != EEBFResPending) {
                    ret = EEBFResInvalidState;
                } else {
                    mResult = aResult;
                }
            }

            /* Notify after releasing the mutex so the awakened waiter can
             * acquire it immediately and read the published result. */
            if (ret == EEBFResOk) {
                mCnd.notify_all();
            }
        }

        return ret;
    }

    /*
     * Block until the participant publishes its completion result.
     * The predicate handles spurious wakeups without exposing synchronization
     * primitives to the coordinator.
     */
    EEBFResult Wait() {
        std::unique_lock<std::mutex> lock(mMtx);
        mCnd.wait(lock, [this]() { return mResult != EEBFResPending; });
        return mResult;
    }

private:

    std::mutex mMtx;
    std::condition_variable mCnd;
    EEBFResult mResult = EEBFResPending;
};

}  // namespace ebf

#endif /* CEBFSHUTDOWNWAITCONTEXT_HPP_ */
