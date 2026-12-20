/*****************************************************************************
 * CEBFAsyncTaskPool.hpp - EBF Async task pool implementation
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

#include <mutex>

#include "CEBFAsyncTaskProcessor.hpp"
#include "CEBFAsyncTaskThread.hpp"
#include "CEBFLogger.hpp"
#include "CEBFramework.hpp"
#include "IEBFAsyncTask.hpp"
#include "TEBFAsyncTaskEvent.hpp"

using namespace std;

const char* CEBFAsyncTaskThread::StrEATState[] = {
    "EATStateEmpty", "EATStatePending", "EATStateRunning", "EATStateActive",
    "EATStateMax"};

CEBFAsyncTaskThread::CEBFAsyncTaskThread(IEBFramework& aEBF)
    : mEBF(aEBF)
    , mState(EATStateEmpty)
    , mExit(false)
    , mThread([this] { exec(); }) {
    static_assert(
        sizeof(StrEATState) / sizeof(StrEATState[0]) == EATStateMax + 1,
        "StrEATState & EEATState size mismatch");
    EBF_TRACE_FUNC();
}

CEBFAsyncTaskThread::~CEBFAsyncTaskThread() {
    exit();
    if (mThread.joinable()) {
        mThread.join();
    }
}

bool CEBFAsyncTaskThread::operator==(const IEBFAsyncTask& aInstance) const {
    return operator==(aInstance.Name());
}

EEBFResult CEBFAsyncTaskThread::Set(
    const std::shared_ptr<IEBFAsyncTask>& aTask) {
    EEBFResult ret = EEBFResOk;

    if (mState != EATStateEmpty) {
        EBF_LOG_ERROR("Task state is %s, cannot set new task %s!",
                      StrEATState[(int)mState], aTask->Name().c_str());
        ret = EEBFResInvalidState;
    } else {
        lock_guard<mutex> lock(mTaskMtx);
        (void)lock;

        if (mTask) {
            EBF_LOG_ERROR(
                "Task state is %s but the task is not empty, cannot set it!",
                StrEATState[(int)mState], aTask->Name().c_str());
            ret = EEBFResAlreadyExists;
        } else {
            mTask = aTask;
            mName = aTask->Name();
            mState = EATStatePending;
            dynamic_cast<CEBFramework&>(mEBF).NotifyAsyncTaskPending(Name(),
                                                                     ret);
            EBF_LOG_DEBUG("Set new task %s", Name().c_str());
        }
    }

    return ret;
}

EEBFResult CEBFAsyncTaskThread::Exec() {
    EEBFResult ret = EEBFResOk;

    if (mState != EATStatePending) {
        EBF_LOG_ERROR("Task state is %s, cannot exec it!",
                      StrEATState[(int)mState]);
        ret = EEBFResInvalidState;
    } else {
        mState = EATStateRunning;
        EBF_LOG_DEBUG("Set new task %s", Name().c_str());
        notify();
    }

    return ret;
}

void CEBFAsyncTaskThread::exec() {
    for (;;) {

        {
            unique_lock<mutex> lock(mTaskMtx);

            // Waiting for either exit or new task
            EBF_LOG_TRACE_NA("Waiting for either exit or new task...");
            mTaskCnd.wait(lock, [this] { return mExit || mTaskReady; });
            mTaskReady = false;

            // Exit upon appropriate flag
            if (mExit) {
                EBF_LOG_TRACE_NA("Exit received, complete thread");
                break;
            }
        }

        // Run task outside of the mutex
        if (EATStateRunning == mState) {
            EEBFResult res = EEBFResOk;

            EBF_LOG_INFO("Run task %s...", Name().c_str());
            mState = EATStateActive;
            dynamic_cast<CEBFramework&>(mEBF).NotifyAsyncTaskStarted(Name(),
                                                                     EEBFResOk);
            shared_ptr<IEBFAsyncTaskEvent> resEvent;

            try {
                res = mTask->Exec(mEBF);
                resEvent = mTask->GetResult(res);
            } catch (...) {
                res = EEBFResUnknown;
                resEvent =
                    make_shared<CEBFAsyncTaskCompletedEvent>(Name(), res);
            }

            EBF_LOG_INFO("Task %s completed, result: %s", Name().c_str(),
                         StrEEBFResult[(int)res]);
            dynamic_cast<CEBFramework&>(mEBF).NotifyAsyncTaskCompleted(
                Name(), *resEvent);

            mTask.reset();
            mName = "";
            mState = EATStateEmpty;
        } else {
            EBF_LOG_ERROR("Cannot run task %s, wrong state: %s!",
                          Name().c_str(), StrEATState[(int)mState]);
        }
    }
}

void CEBFAsyncTaskThread::notify() {
    unique_lock<mutex> lock(mTaskMtx);
    (void)lock;

    mTaskReady = true;
    mTaskCnd.notify_one();
}

void CEBFAsyncTaskThread::exit() {
    mExit = true;
    notify();
}

CEBFAsyncTaskPool::CEBFAsyncTaskPool(CEBFramework& aEBF) : mEBF(aEBF) {
    EBF_TRACE_FUNC();
}
