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

#include <cxxabi.h>
#include <mutex>

#include "CEBFAsyncTaskProcessor.hpp"
#include "CEBFAsyncTaskThread.hpp"
#include "CEBFLogger.hpp"
#include "CEBFShutdownThreadRegistrator.hpp"
#include "CEBFWatchdog.hpp"
#include "IEBFAsyncTask.hpp"
#include "IEBFrameworkInternal.hpp"
#include "TEBFAsyncTaskEvent.hpp"

namespace ebf {

using namespace std;

const char* CEBFAsyncTaskThread::StrEATState[] = {
    "EATStateEmpty", "EATStateRunning", "EATStateActive", "EATStateFailed",
    "EATStateMax"};

CEBFAsyncTaskThread::CEBFAsyncTaskThread(IEBFrameworkInternal& aEBF)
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

EEBFResult CEBFAsyncTaskThread::Exec(
    const std::shared_ptr<IEBFAsyncTask>& aTask) {
    EEBFResult ret = EEBFResOk;

    if (mState != EATStateEmpty) {
        EBF_LOG_ERROR("Task state is %s, cannot set new task %s!",
                      StrEATState[(int)mState], aTask->Name().c_str());
        ret = EEBFResInvalidState;
    } else {

        {
            lock_guard<mutex> lock(mTaskMtx);
            (void)lock;

            if (mTask) {
                EBF_LOG_ERROR(
                    "Task state is %s but the task is not empty, cannot set "
                    "it!",
                    StrEATState[(int)mState], aTask->Name().c_str());
            }

            mTask = aTask;
            mState = EATStateRunning;
            EBF_LOG_DEBUG("Run new task %s", aTask->Name().c_str());
        }
        notify();
    }

    return ret;
}
const std::string CEBFAsyncTaskThread::Name() const {
    std::lock_guard<std::mutex> lock(mTaskMtx);
    (void)lock;

    return (mTask) ? mTask->Name() : "";
}

void CEBFAsyncTaskThread::exec() {
    CEBFShutdownThreadRegistrator threadRegistration(mEBF);

    if (threadRegistration.Result() != EEBFResOk) {
        mState = EATStateFailed;
        EBF_LOG_ERROR_NA(
            "Cannot register AsyncTask worker thread for shutdown tracking");
    } else {
        for (;;) {
            std::shared_ptr<IEBFAsyncTask> task;

            {
                unique_lock<mutex> lock(mTaskMtx);

                // Waiting for either exit or new task
                EBF_LOG_TRACE_NA("Waiting for either exit or new task...");
                mTaskCnd.wait(lock, [this] { return mExit || mTaskReady; });
                mTaskReady = false;
                task = mTask;
            }

            // Exit upon appropriate flag
            if (mExit) {
                EBF_LOG_TRACE_NA("Exit received, complete thread");
                break;
            }

            // Run task outside of the mutex
            if (EATStateRunning == mState) {
                EEBFResult res = EEBFResOk;
                shared_ptr<IEBFAsyncTaskEvent> resEvent;

                assert(task);
                EBF_LOG_INFO("Run task %s...", task->Name().c_str());
                mState = EATStateActive;
                mEBF.NotifyAsyncTaskStarted(task->Name(), EEBFResOk);
                mEBF.NotifyThreadRun();

                /*
                 * Keep watchdog activation and user-callback accounting
                 * exception-safe. Local guards are sufficient because this
                 * lifecycle is specific to the AsyncTask worker.
                 */
                class CWatchdogCooldownGuard {
                public:
                    CWatchdogCooldownGuard(IEBFrameworkInternal& aEBF,
                                           const std::string& aName,
                                           uint32_t aTimeoutMs)
                        : mEBF(aEBF), mName(aName), mActive(false) {
                        if (aTimeoutMs != EBF_NO_WATCHDOG) {
                            mActive = (mEBF.Watch(mName, aTimeoutMs) ==
                                       EEBFResOk);
                        }
                    }

                    ~CWatchdogCooldownGuard() noexcept {
                        if (mActive) {
                            (void)mEBF.CoolDown(mName);
                        }
                    }

                private:
                    IEBFrameworkInternal& mEBF;
                    const std::string& mName;
                    bool mActive;
                };

                class CUserCallbackGuard {
                public:
                    explicit CUserCallbackGuard(IEBFrameworkInternal& aEBF)
                        : mEBF(aEBF) {
                        mEBF.EnterUserCallback();
                    }

                    ~CUserCallbackGuard() noexcept {
                        mEBF.LeaveUserCallback();
                    }

                private:
                    IEBFrameworkInternal& mEBF;
                };

                CWatchdogCooldownGuard watchdogGuard(
                    mEBF, task->Name(), task->Timeout());

                /*
                 * Exec() and GetResult() are one logical user-code scope.
                 * The guard also releases the callback counter when POSIX
                 * deferred cancellation unwinds through this function.
                 */
                CUserCallbackGuard callbackGuard(mEBF);
                try {
                    res = task->Exec(mEBF);
                    resEvent = task->GetResult(res);
                } catch (abi::__forced_unwind&) {
                    // Forward this special exception for pthread_cancel support.
                    throw;
                } catch (...) {
                    res = EEBFResUnknown;
                }

                EBF_LOG_INFO("Task %s completed, result: %s",
                             task->Name().c_str(), StrEEBFResult[(int)res]);
                if (!resEvent) {
                    resEvent = make_shared<CEBFAsyncTaskCompletedEvent>(
                        task->Name(), res);
                }

                {
                    lock_guard<mutex> lock(mTaskMtx);
                    (void)lock;

                    mTask.reset();
                }
                mState = EATStateEmpty;

                mEBF.NotifyAsyncTaskCompleted(task->Name(), *resEvent);
                mEBF.NotifyThreadFree();
            } else {
                if (task) {
                    EBF_LOG_ERROR("Cannot run task %s, wrong state: %s!",
                                  task->Name().c_str(),
                                  StrEATState[(int)mState]);
                } else {
                    EBF_LOG_ERROR("Cannot run task, wrong state: %s!",
                                  StrEATState[(int)mState]);
                }
            }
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

}  // namespace ebf
