/*****************************************************************************
 * CEBFAsyncTaskProcessor.hpp - EBF Async task processing class declaration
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

#ifndef CEBFASYNCTASKPROCESSOR_HPP
#define CEBFASYNCTASKPROCESSOR_HPP

#include <condition_variable>
#include <list>
#include <mutex>
#include <string>
#include <thread>

#include "IEBFAsyncTaskProcessor.hpp"
#include "IEBFShutdownParticipant.hpp"

namespace ebf {

class CEBFAsyncTaskThread;
class CEBFAnyAsyncTaskCompletedEventConsumer;
class CEBFThreadPoolTimerExpiredEventConsumer;
class CEBFThreadRunEventConsumer;
class CEBFThreadFreeEventConsumer;

class CEBFAsyncTaskProcessor : public IEBFAsyncTaskProcessor,
                               public IEBFShutdownParticipant {
public:
    CEBFAsyncTaskProcessor(IEBFrameworkInternal& aEBF);
    virtual ~CEBFAsyncTaskProcessor();

    EEBFResult ExecAsyncTask(
        const std::shared_ptr<IEBFAsyncTask>& aTask) override;

    void ReduceThreadPool();
    void EnqueueNextTask();
    void OnTaskCompleted();
    void OnWorkerExited();

    /* IEBFShutdownParticipant */
    EEBFResult PrepareShutdown(uint32_t aPolicy) override;
    EEBFResult StartShutdown() override;
    EEBFResult WaitForShutdownComplete(
        std::shared_ptr<CEBFShutdownWaitContext> aContext) override;
    EEBFResult FinalizeShutdown() override;
    void WaitForDetachedTasks() override;
    void NotifyOnPolicyChange(uint32_t aNewPolicy) override;

protected:
    EEBFResult init() override;
    void enqueueNextTask(
        const std::shared_ptr<IEBFAsyncTask>& aTrackedTask = nullptr,
        bool* aTrackedTaskAccepted = nullptr);
    EEBFResult applyShutdownPolicy(uint32_t aPolicy);
    void requestWorkerExit();
    void notifyShutdownCompletion();

protected:
    const uint32_t mHWCoreCount;
    const uint32_t mMaxThreadsCount;

    // Consumers
    std::unique_ptr<CEBFAnyAsyncTaskCompletedEventConsumer>
        mAnyAsyncTaskCompletedEventConsumer;
    std::unique_ptr<CEBFThreadPoolTimerExpiredEventConsumer>
        mThreadPoolTimerExpiredEventConsumer;
    std::unique_ptr<CEBFThreadRunEventConsumer> mThreadRunEventConsumer;
    std::unique_ptr<CEBFThreadFreeEventConsumer> mThreadFreeEventConsumer;

    // Tasks
    mutable std::mutex mAsyncTaskMtx;
    std::list<std::shared_ptr<IEBFAsyncTask>> mPendingAsyncTask;
    std::list<std::shared_ptr<CEBFAsyncTaskThread>> mActiveAsyncTask;

    bool mShutdownPrepared = false;
    bool mShutdownStarted = false;
    uint32_t mShutdownPolicy = EBF_SF_NONE;
    std::mutex mShutdownMtx;
    std::shared_ptr<CEBFShutdownWaitContext> mShutdownWaitContext;
};

}  // namespace ebf

#endif  // CEBFASYNCTASKPROCESSOR_HPP
