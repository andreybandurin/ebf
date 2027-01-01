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

#if defined(__GNUC__) && defined(__unix__)
#include <cxxabi.h>
#endif
#include <cstring>
#include <mutex>

#include "IEBFPlatformDependent.hpp"

#if defined(_WIN32) || defined(_WIN64)
#include <windows.h>
#else
#include <pthread.h>
#include <signal.h>
#endif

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

const char* CEBFAsyncTaskThread::strState(EATState aState) {
    static const char* const names[] = {"EATStateEmpty",  "EATStateRunning",
                                        "EATStateActive", "EATStateFailed",
                                        "EATStateExited", "EATStateMax"};
    static_assert(sizeof(names) / sizeof(names[0]) == EATStateMax + 1,
                  "EATState name table size mismatch");
    const int index = static_cast<int>(aState);
    return (index >= 0 && index <= EATStateMax) ? names[index]
                                                : names[EATStateMax];
}

CEBFAsyncTaskThread::CEBFAsyncTaskThread(IEBFrameworkInternal& aEBF,
                                         CEBFAsyncTaskProcessor& aProcessor)
    : mEBF(aEBF), mProcessor(aProcessor), mState(EATStateEmpty), mExit(false) {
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
    } else {
        mNativeThreadHandle = getNativeThreadHandle(mThread);
    }
}

CEBFAsyncTaskThread::~CEBFAsyncTaskThread() {
    exit();
    Join();
    closeNativeThreadHandle(mNativeThreadHandle);
    mNativeThreadHandle = NativeThreadHandle();
}

EEBFResult CEBFAsyncTaskThread::CancelPending() {
    EEBFResult ret = EEBFResNoEntity;
    shared_ptr<IEBFAsyncTask> task;
    {
        lock_guard<mutex> lock(mTaskMtx);
        (void)lock;
        if (mState == EATStateRunning && mTask) {
            task = mTask;
            mTask.reset();
            mTaskReady = false;
            mState = EATStateEmpty;
            ret = EEBFResOk;
        }
    }
    if (task) {
        mEBF.NotifyAsyncTaskCompleted(
            task->Name(),
            CEBFAsyncTaskCompletedEvent(task->Name(), EEBFResInvalidState));
    }
    return ret;
}

EEBFResult CEBFAsyncTaskThread::CancelRunning() {
    lock_guard<mutex> nativeLock(mNativeThreadMtx);
    (void)nativeLock;
    EEBFResult ret = EEBFResNotSupported;

    // Serialize the cancellation request with the worker's transition to
    // Empty, so a completed task is not mistaken for a running one.
    lock_guard<mutex> taskLock(mTaskMtx);
    (void)taskLock;
    if (mState == EATStateActive && mTask) {
#if defined(__unix__)
        ret = (pthread_cancel(mNativeThreadHandle) == 0) ? EEBFResOk
                                                         : EEBFResIOError;
#elif defined(_WIN32) || defined(_WIN64)
        if (isValidNativeThreadHandle(mNativeThreadHandle)) {
            if (::CancelSynchronousIo(mNativeThreadHandle)) {
                ret = EEBFResOk;
            } else if (::GetLastError() == ERROR_NOT_FOUND) {
                ret = EEBFResNotSupported;
            } else {
                ret = EEBFResIOError;
            }
        } else {
            ret = EEBFResIOError;
        }
#endif
    }
    return ret;
}

#if defined(__unix__)
static void asyncTaskThreadExitHandler(int) {
    pthread_exit(0);
}
#endif

EEBFResult CEBFAsyncTaskThread::Kill() {
    lock_guard<mutex> nativeLock(mNativeThreadMtx);
    (void)nativeLock;
    EEBFResult ret = EEBFResNotSupported;

#if defined(__unix__)
    {
        // Keep task state stable until the signal has been delivered.
        lock_guard<mutex> taskLock(mTaskMtx);
        (void)taskLock;
        if ((mState == EATStateActive || mState == EATStateRunning) && mTask) {
            struct sigaction actions;
            memset(&actions, 0, sizeof(actions));
            sigemptyset(&actions.sa_mask);
            actions.sa_flags = 0;
            actions.sa_handler = asyncTaskThreadExitHandler;
            if (sigaction(SIGUSR1, &actions, NULL) == 0) {
                ret = (pthread_kill(mNativeThreadHandle, SIGUSR1) == 0)
                          ? EEBFResOk
                          : EEBFResIOError;
            } else {
                ret = EEBFResIOError;
            }
        } else {
            ret = EEBFResNoEntity;
        }
    }
#elif defined(_WIN32) || defined(_WIN64)
    std::string taskName;
    if (isValidNativeThreadHandle(mNativeThreadHandle)) {
        {
            /*
             * Hold the task mutex while terminating. The worker may otherwise
             * be interrupted while owning it, leaving the task object locked.
             */
            lock_guard<mutex> taskLock(mTaskMtx);
            (void)taskLock;
            if ((mState == EATStateActive || mState == EATStateRunning) &&
                mTask) {
                taskName = mTask->Name();
                lock_guard<mutex> callbackLock(mCallbackMtx);
                (void)callbackLock;
                ret = ::TerminateThread(mNativeThreadHandle, 0)
                          ? EEBFResOk
                          : EEBFResIOError;
                if (ret == EEBFResOk && mCallbackActive) {
                    mCallbackActive = false;
                    mEBF.LeaveUserCallback();
                }
            } else {
                ret = EEBFResNoEntity;
            }
        }
        if (ret == EEBFResOk) {
            mEBF.NotifyWatchdogDone(taskName);
            mEBF.UnregisterShutdownThread(mNativeThreadHandle);
            closeNativeThreadHandle(mNativeThreadHandle);
            mNativeThreadHandle = NativeThreadHandle();
            notifyThreadExited();
        }
    } else {
        ret = EEBFResIOError;
    }
#endif
    return ret;
}

EEBFResult CEBFAsyncTaskThread::Detach() {
    lock_guard<mutex> nativeLock(mNativeThreadMtx);
    (void)nativeLock;
    EEBFResult ret = EEBFResOk;
    const std::string taskName = Name();

    {
        // Serialize with callback entry/exit. Once detached, the callback
        // counter no longer blocks coordinated shutdown.
        lock_guard<mutex> callbackLock(mCallbackMtx);
        (void)callbackLock;
        if (mThread.joinable()) {
            try {
                mThread.detach();
            } catch (...) {
                ret = EEBFResIOError;
            }
        }

        if (ret == EEBFResOk) {
            mDetached = true;
            if (mCallbackActive) {
                mCallbackActive = false;
                mEBF.LeaveUserCallback();
            }
        }
    }

    if (ret == EEBFResOk) {
        // Stop watchdog tracking without terminating the detached worker.
        mEBF.NotifyWatchdogDone(taskName);
        lock_guard<mutex> lock(mExitMtx);
        (void)lock;
        mExitCnd.notify_all();
    }
    return ret;
}

void CEBFAsyncTaskThread::RequestExit() {
    exit();
}

void CEBFAsyncTaskThread::WaitForExit() {
    unique_lock<mutex> lock(mExitMtx);
    mExitCnd.wait(lock, [this]() { return mThreadFinished.load(); });
}

void CEBFAsyncTaskThread::Join() {
    lock_guard<mutex> nativeLock(mNativeThreadMtx);
    (void)nativeLock;
    if (mThread.joinable() && mThread.get_id() != this_thread::get_id()) {
        mThread.join();
    }
}

void CEBFAsyncTaskThread::notifyThreadExited() {
    shared_ptr<IEBFAsyncTask> cancelledTask;
    bool notifyProcessor = true;
    {
        lock_guard<mutex> lock(mTaskMtx);
        (void)lock;
        if ((mState == EATStateActive || mState == EATStateRunning) && mTask) {
            cancelledTask = mTask;
            mTask.reset();
        }
        if (mState == EATStateFailed) {
            // A worker that failed during startup is removed by the creator.
            // Avoid calling back into the processor while it may still hold
            // the pool mutex around worker construction.
            notifyProcessor = false;
        } else {
            mState = EATStateExited;
        }
    }

    if (cancelledTask) {
        mEBF.NotifyAsyncTaskCompleted(
            cancelledTask->Name(),
            CEBFAsyncTaskCompletedEvent(cancelledTask->Name(),
                                        EEBFResInvalidState));
        mProcessor.OnTaskCompleted();
    }

    {
        lock_guard<mutex> lock(mExitMtx);
        mThreadExited = true;
    }

    // Notify the processor after publishing the exited state. It may now
    // complete the shared context that the shutdown coordinator is waiting on.
    if (notifyProcessor) {
        mProcessor.OnWorkerExited();
    }

    // Keep detached worker objects alive until their final processor callback
    // has returned. The framework destructor waits for this stronger state.
    {
        lock_guard<mutex> lock(mExitMtx);
        mThreadFinished = true;
        mExitCnd.notify_all();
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
                      strState(mState), aTask->Name().c_str());
        ret = EEBFResInvalidState;
    } else {

        {
            lock_guard<mutex> lock(mTaskMtx);
            (void)lock;

            if (mTask) {
                EBF_LOG_ERROR(
                    "Task state is %s but the task is not empty, cannot set "
                    "it!",
                    strState(mState), aTask->Name().c_str());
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
    /*
     * Keep watchdog activation and user-callback accounting
     * exception-safe. Local guards are sufficient because this
     * lifecycle is specific to the AsyncTask worker.
     */
    class CWatchdogCooldownGuard {
    public:
        CWatchdogCooldownGuard(IEBFrameworkInternal& aEBF,
                               const std::string& aName, uint32_t aTimeoutMs)
            : mEBF(aEBF), mName(aName), mActive(false) {
            if (aTimeoutMs != EBF_NO_WATCHDOG) {
                mActive = (mEBF.Watch(mName, aTimeoutMs) == EEBFResOk);
            }
        }

        ~CWatchdogCooldownGuard() noexcept {
            if (mActive) {
                (void)mEBF.CoolDown(mName);
            }
        }

    private:
        IEBFrameworkInternal& mEBF;
        const std::string mName;
        bool mActive;
    };

    class CUserCallbackGuard {
    public:
        explicit CUserCallbackGuard(CEBFAsyncTaskThread& aThread)
            : mThread(aThread) {
            lock_guard<mutex> lock(mThread.mCallbackMtx);
            if (!mThread.mDetached) {
                mThread.mEBF.EnterUserCallback();
                mThread.mCallbackActive = true;
            }
        }

        ~CUserCallbackGuard() noexcept {
            lock_guard<mutex> lock(mThread.mCallbackMtx);
            if (mThread.mCallbackActive) {
                mThread.mCallbackActive = false;
                mThread.mEBF.LeaveUserCallback();
            }
        }

    private:
        CEBFAsyncTaskThread& mThread;
    };

    class CThreadExitGuard {
    public:
        explicit CThreadExitGuard(CEBFAsyncTaskThread& aThread)
            : mThread(aThread) {}
        ~CThreadExitGuard() { mThread.notifyThreadExited(); }

    private:
        CEBFAsyncTaskThread& mThread;
    };

    CThreadExitGuard exitGuard(*this);
    (void)exitGuard;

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
                if (task && mState == EATStateRunning) {
                    mState = EATStateActive;
                }
            }

            // Exit upon appropriate flag
            if (mExit && !task) {
                EBF_LOG_TRACE_NA("Exit received, complete thread");
                break;
            }

            // Run task outside of the mutex
            if (task && EATStateActive == mState) {
                EEBFResult res = EEBFResOk;
                shared_ptr<IEBFAsyncTaskEvent> resEvent;

                assert(task);
                EBF_LOG_INFO("Run task %s...", task->Name().c_str());
                mEBF.NotifyAsyncTaskStarted(task->Name(), EEBFResOk);
                mEBF.NotifyThreadRun();

                CWatchdogCooldownGuard watchdogGuard(mEBF, task->Name(),
                                                     task->Timeout());
                (void)watchdogGuard;

                /*
                 * Exec() and GetResult() are one logical user-code scope.
                 * The guard also releases the callback counter when POSIX
                 * deferred cancellation unwinds through this function.
                 */
                CUserCallbackGuard callbackGuard(*this);
                (void)callbackGuard;

                try {
                    res = task->Exec(mEBF);
                    resEvent = task->GetResult(res);
#if defined(__GNUC__) && defined(__unix__)
                } catch (abi::__forced_unwind&) {
                    // pthread_cancel uses this special unwind exception.
                    // It must propagate so the worker's RAII guards can run.
                    throw;
#endif
                } catch (...) {
                    res = EEBFResUnknown;
                }

                EBF_LOG_INFO("Task %s completed, result: %s",
                             task->Name().c_str(), StrEEBFResult(res));
                if (!resEvent) {
                    resEvent = make_shared<CEBFAsyncTaskCompletedEvent>(
                        task->Name(), res);
                }

                {
                    lock_guard<mutex> lock(mTaskMtx);
                    (void)lock;

                    mTask.reset();
                    mState = EATStateEmpty;
                }

                mEBF.NotifyAsyncTaskCompleted(task->Name(), *resEvent);
                mEBF.NotifyThreadFree();
                mProcessor.OnTaskCompleted();
            } else {
                if (task) {
                    EBF_LOG_ERROR("Cannot run task %s, wrong state: %s!",
                                  task->Name().c_str(), strState(mState));
                } else {
                    EBF_LOG_ERROR("Cannot run task, wrong state: %s!",
                                  strState(mState));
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
