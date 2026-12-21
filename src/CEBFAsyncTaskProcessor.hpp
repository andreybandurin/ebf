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

class CEBFAsyncTaskThread;
class CEBFramework;
class CEBFAnyAsyncTaskPendingEventConsumer;
class CEBFAnyAsyncTaskCompletedEventConsumer;
class CEBFThreadPoolTimerExpiredEventConsumer;
class CEBFThreadRunEventConsumer;
class CEBFThreadFreeEventConsumer;

class CEBFAsyncTaskProcessor : public IEBFAsyncTaskProcessor {
public:
    CEBFAsyncTaskProcessor(CEBFramework& aEBF);
    virtual ~CEBFAsyncTaskProcessor();

    EEBFResult Init() override;

    EEBFResult ExecAsyncTask(
        const std::shared_ptr<IEBFAsyncTask>& aTask) override;

    void ReduceThreadPool();
    void RunPendingTask();
    void EnqueueNextTask();

protected:
    void enqueueNextTask();

protected:
    const uint32_t mHWCoreCount;
    const uint32_t mMaxThreadsCount;
    std::list<std::shared_ptr<IEBFAsyncTask>> mPendingAsyncTask;
    std::list<std::shared_ptr<CEBFAsyncTaskThread>> mActiveAsyncTask;
    CEBFramework& mFramework;
    mutable std::mutex mAsyncTaskMtx;

    // Consumers
    std::unique_ptr<CEBFAnyAsyncTaskPendingEventConsumer>
        mAnyAsyncTaskPendingEventConsumer;
    std::unique_ptr<CEBFAnyAsyncTaskCompletedEventConsumer>
        mAnyAsyncTaskCompletedEventConsumer;
    std::unique_ptr<CEBFThreadPoolTimerExpiredEventConsumer>
        mThreadPoolTimerExpiredEventConsumer;
    std::unique_ptr<CEBFThreadRunEventConsumer> mThreadRunEventConsumer;
    std::unique_ptr<CEBFThreadFreeEventConsumer> mThreadFreeEventConsumer;
};

#endif  // CEBFASYNCTASKPROCESSOR_HPP
