/*****************************************************************************
 * CEBFAsyncTaskProcessor.cpp - EBF Async task processing implementation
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

#include <algorithm>

#include "CEBFAsyncTaskProcessor.hpp"
#include "CEBFAsyncTaskThread.hpp"
#include "CEBFLogger.hpp"
#include "CEBFramework.hpp"
#include "IEBFAsyncTask.hpp"
#include "TEBFAsyncTaskEvent.hpp"
#include "TEBFTimerEvent.hpp"

using namespace std;

#define THREAD_POOL_TIMER_NAME "_EBF:ThreadPool"
#define THREAD_POOLTIMEOUT_MS 3600000

class CEBFThreadPoolTimerExpiredEventConsumer
    : public IEBFTimerExpiredEventConsumer {
public:
    CEBFThreadPoolTimerExpiredEventConsumer(IEBFramework& aEBF,
                                            CEBFAsyncTaskProcessor& aParent)
        : IEBFTimerExpiredEventConsumer(""), mEBF(aEBF), mParent(aParent) {}
    virtual ~CEBFThreadPoolTimerExpiredEventConsumer() {
        mEBF.UnsubscribeConsumer(this);
    }

    void HandleEvent(const CEBFTimerExpiredEvent&) {
        EBF_LOG_DEBUG_NA(
            "Thread pool timout expired, try to reduce thread pool size");
        mParent.ReduceThreadPool();
        mEBF.SubscribeConsumer(this);
    }

protected:
    IEBFramework& mEBF;
    CEBFAsyncTaskProcessor& mParent;
};

class CEBFAnyAsyncTaskCompletedEventConsumer
    : public IEBFAsyncTaskCompletedEventConsumer {
public:
    CEBFAnyAsyncTaskCompletedEventConsumer(IEBFramework& aEBF,
                                           CEBFAsyncTaskProcessor& aParent)
        : IEBFAsyncTaskCompletedEventConsumer("")
        , mEBF(aEBF)
        , mParent(aParent) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CEBFAnyAsyncTaskCompletedEventConsumer() {
        mEBF.UnsubscribeConsumer(this);
    }

    void HandleEvent(const CEBFAsyncTaskCompletedEvent&) {
        EBF_LOG_DEBUG_NA("An async task completed, try to run a new one");
        mParent.RunPendingTask();
    }

protected:
    IEBFramework& mEBF;
    CEBFAsyncTaskProcessor& mParent;
};

CEBFAsyncTaskProcessor::CEBFAsyncTaskProcessor(IEBFramework& aEBF)
    : IEBFAsyncTaskProcessor(aEBF)
    , mThreadPoolTimerExpiredEventConsumer(
          new CEBFThreadPoolTimerExpiredEventConsumer(aEBF, *this))
    , mAsyncTaskCompletedEventConsumer(
          new CEBFAnyAsyncTaskCompletedEventConsumer(aEBF, *this)) {
    EBF_TRACE_FUNC();
}

CEBFAsyncTaskProcessor::~CEBFAsyncTaskProcessor() {
    EBF_TRACE_FUNC();
}

EEBFResult CEBFAsyncTaskProcessor::Init() {
    EEBFResult ret = EEBFResOk;

    EBF_LOG_DEBUG_NA("Initied");

    return ret;
}

EEBFResult CEBFAsyncTaskProcessor::ExecAsyncTask(
    const std::shared_ptr<IEBFAsyncTask>& aTask) {
    EEBFResult ret = EEBFResOk;

    do {
        bool added = false;
        lock_guard<mutex> lock(mAsyncTaskMtx);
        (void)lock;

        if (find_if(mPendingAsyncTask.cbegin(), mPendingAsyncTask.cend(),
                    [&](const std::shared_ptr<IEBFAsyncTask>& aItem) {
                        return *aItem == *aTask;
                    }) == mPendingAsyncTask.cend()) {
            ret = EEBFResAlreadyExists;
            EBF_LOG_WARNING("%s async task already exists!",
                            aTask->Name().c_str());
        }
        // Check for free thread
        for (auto& thread : mActiveAsyncTask) {
            if (CEBFAsyncTaskThread::EATStateEmpty == thread->State()) {
                added = EEBFResOk == thread->Set(aTask) && thread->Exec();
            }
        }

        // Add Immediately priority task anyway
        // also add in case thread pool is extendable
        if (!added) {
            if (aTask->Priority() == EEBFTaskPriImmediately ||
                mActiveAsyncTask.size() < mMaxThreadCount) {
                mActiveAsyncTask.emplace_back(new CEBFAsyncTaskThread(mEBF));
                continue;
            } else {
                mPendingAsyncTask.emplace_back(aTask);
                ret = EEBFResPending;
            }
        }

        break;
    } while (1);

    return ret;
}
