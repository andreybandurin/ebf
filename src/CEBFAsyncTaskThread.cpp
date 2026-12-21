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
#include "CEBFWatchdog.hpp"
#include "CEBFramework.hpp"
#include "IEBFAsyncTask.hpp"
#include "TEBFAsyncTaskEvent.hpp"

using namespace std;

const char* CEBFAsyncTaskThread::StrEATState[] = {
    "EATStateEmpty",  "EATStatePending", "EATStateRunning",
    "EATStateActive", "EATStateFailed",  "EATStateMax"};

CEBFAsyncTaskThread::CEBFAsyncTaskThread(CEBFramework& aEBF)
    : mEBF(aEBF), mState(EATStateEmpty), mExit(false) {
    static_assert(
        sizeof(StrEATState) / sizeof(StrEATState[0]) == EATStateMax + 1,
        "StrEATState & EEATState size mismatch");
    EBF_TRACE_FUNC();
    try {
        mThread = std::move(thread([this] { exec(); }));
    } catch (const exception& e) {
        EBF_LOG_ERROR("Cannot start thread: %s!", e.what());
    } catch (...) {
        EBF_LOG_ERROR_NA("Cannot start thread: unknown error!");
    }

    if (!mThread.joinable()) {
        mState = EATStateFailed;
    }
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
            mEBF.NotifyThreadRun();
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
        EBF_LOG_DEBUG("Run new task %s", Name().c_str());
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
        }

        // Exit upon appropriate flag
        if (mExit) {
            EBF_LOG_TRACE_NA("Exit received, complete thread");
            break;
        }

        // Run task outside of the mutex
        if (EATStateRunning == mState) {
            EEBFResult res = EEBFResOk;

            EBF_LOG_INFO("Run task %s...", Name().c_str());
            mState = EATStateActive;
            mEBF.NotifyAsyncTaskStarted(Name(), EEBFResOk);
            shared_ptr<IEBFAsyncTaskEvent> resEvent;

            try {
                if (mTask->Timeout() != EBF_NO_WATCHDOG) {
                    mEBF.Watchdog().WatchMe(mTask->Name(), mTask->Timeout());
                    res = mTask->Exec(mEBF);
                    mEBF.Watchdog().CoolDown(mTask->Name());
                } else {
                    res = mTask->Exec(mEBF);
                }
                resEvent = mTask->GetResult(res);
            } catch (...) {
                res = EEBFResUnknown;
            }

            EBF_LOG_INFO("Task %s completed, result: %s", Name().c_str(),
                         StrEEBFResult[(int)res]);
            if (!resEvent) {
                resEvent =
                    make_shared<CEBFAsyncTaskCompletedEvent>(Name(), res);
            }
            mEBF.NotifyAsyncTaskCompleted(Name(), *resEvent);
            mEBF.NotifyThreadFree();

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
    lock_guard<mutex> lock(mTaskMtx);
    (void)lock;

    mTaskReady = true;
    mTaskCnd.notify_one();
}

void CEBFAsyncTaskThread::exit() {
    mExit = true;
    notify();
}
