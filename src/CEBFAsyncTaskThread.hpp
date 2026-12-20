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

class IEBFramework;
class CEBFramework;
class IEBFAsyncTask;
class CEBFAsyncTaskProcessor;

class CEBFAsyncTaskThread {
public:
    CEBFAsyncTaskThread(IEBFramework& aEBF);
    virtual ~CEBFAsyncTaskThread();

    CEBFAsyncTaskThread(const CEBFAsyncTaskThread&) = delete;
    CEBFAsyncTaskThread(CEBFAsyncTaskThread&&) = delete;
    CEBFAsyncTaskThread& operator=(const CEBFAsyncTaskThread&) = delete;
    CEBFAsyncTaskThread& operator=(CEBFAsyncTaskThread&&) = delete;

    enum EATState {
        EATStateEmpty = 0,
        EATStatePending,
        EATStateRunning,
        EATStateActive,
        EATStateMax
    };

    bool operator==(const CEBFAsyncTaskThread& aInstance) const {
        return operator==(aInstance.Name());
    }
    bool operator==(const IEBFAsyncTask& aInstance) const;
    bool operator==(const std::string& aName) const { return Name() == aName; }

    virtual EEBFResult Set(const std::shared_ptr<IEBFAsyncTask>& aTask);
    virtual EEBFResult Exec();

    EATState State() const { return mState; }
    const std::string Name() const {
        std::lock_guard<std::mutex> lock(mTaskMtx);
        (void)lock;

        return mName;
    }

protected:
    /* Thread function */
    void exec();
    /* Spurious wakeup safe notification */
    void notify();
    /* Exit the thread */
    void exit();

public:
    static const char* StrEATState[];

protected:
    IEBFramework& mEBF;
    std::atomic<EATState> mState;

    std::shared_ptr<IEBFAsyncTask> mTask;
    mutable std::mutex mTaskMtx;
    std::condition_variable mTaskCnd;
    bool mTaskReady = false;

    std::atomic_bool mExit;
    std::string mName = "";

    std::thread mThread;
};

class CEBFAsyncTaskPool {
public:
    CEBFAsyncTaskPool(CEBFramework& aEBF);

protected:
    IEBFramework& mEBF;
};

#endif  // CEBFASYNCTASKTHREAD_H
