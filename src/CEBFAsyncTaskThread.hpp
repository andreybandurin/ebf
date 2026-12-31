/*****************************************************************************
 * CEBFAsyncTaskPool.hpp - EBF Async task pool class declaration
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

#ifndef CEBFASYNCTASKTHREAD_H
#define CEBFASYNCTASKTHREAD_H

#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "EBFGeneral.hpp"
#include "IEBFrameworkInternal.hpp"

namespace ebf {

class IEBFAsyncTask;
class CEBFAsyncTaskProcessor;

class CEBFAsyncTaskThread {
public:
    CEBFAsyncTaskThread(IEBFrameworkInternal& aEBF,
                        CEBFAsyncTaskProcessor& aProcessor);
    virtual ~CEBFAsyncTaskThread();

    CEBFAsyncTaskThread(const CEBFAsyncTaskThread&) = delete;
    CEBFAsyncTaskThread(CEBFAsyncTaskThread&&) = delete;
    CEBFAsyncTaskThread& operator=(const CEBFAsyncTaskThread&) = delete;
    CEBFAsyncTaskThread& operator=(CEBFAsyncTaskThread&&) = delete;

    enum EATState {
        EATStateEmpty = 0,
        EATStateRunning,
        EATStateActive,
        EATStateFailed,
        EATStateExited,
        EATStateMax
    };

    bool operator==(const CEBFAsyncTaskThread& aInstance) const {
        return operator==(aInstance.Name());
    }
    bool operator==(const IEBFAsyncTask& aInstance) const;
    bool operator==(const std::string& aName) const { return Name() == aName; }

    virtual EEBFResult Exec(const std::shared_ptr<IEBFAsyncTask>& aTask);
    EEBFResult CancelPending();
    EEBFResult CancelRunning();
    EEBFResult Kill();
    EEBFResult Detach();
    void RequestExit();
    void WaitForExit();
    bool IsExited() const { return mThreadExited; }
    bool IsDetached() const { return mDetached; }
    void Join();

    EATState State() const { return mState; }
    const std::string Name() const;

protected:
    void notifyThreadExited();
    /* Thread function */
    void exec();
    /* Spurious wakeup safe notification */
    void notify();
    /* Exit the thread */
    void exit();

protected:
    static const char* StrState(EATState aState);

protected:
    IEBFrameworkInternal& mEBF;
    CEBFAsyncTaskProcessor& mProcessor;
    std::mutex mCallbackMtx;
    bool mCallbackActive = false;
    std::mutex mExitMtx;
    std::condition_variable mExitCnd;
    std::atomic_bool mThreadExited{false};
    std::atomic_bool mThreadFinished{false};
    std::atomic_bool mDetached{false};
    std::atomic<EATState> mState;

    std::shared_ptr<IEBFAsyncTask> mTask;
    mutable std::mutex mTaskMtx;
    std::condition_variable mTaskCnd;
    bool mTaskReady = false;

    std::atomic_bool mExit;
    std::mutex mNativeThreadMtx;
    NativeThreadHandle mNativeThreadHandle = NativeThreadHandle();
    std::thread mThread;
};

}  // namespace ebf

#endif  // CEBFASYNCTASKTHREAD_H
