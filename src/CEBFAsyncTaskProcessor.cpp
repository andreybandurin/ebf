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
#include "CEBFServiceEvent.hpp"
#include "CEBFramework.hpp"
#include "IEBFAsyncTask.hpp"
#include "TEBFAsyncTaskEvent.hpp"
#include "TEBFTimerEvent.hpp"

using namespace std;

#define THREAD_POOL_TIMER_NAME "_EBF:ThreadPool"
#define THREAD_POOL_TIMEOUT_MS 3600000
#define THREAD_POOL_ABSOLUTE_MAX_SIZE 10
#define THREAD_POOL_MAX_SIZE 4

class CEBFThreadPoolTimerExpiredEventConsumer
    : public IEBFTimerExpiredEventConsumer {
public:
    CEBFThreadPoolTimerExpiredEventConsumer(IEBFramework& aEBF,
                                            CEBFAsyncTaskProcessor& aParent)
        : IEBFTimerExpiredEventConsumer(""), mEBF(aEBF), mParent(aParent) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CEBFThreadPoolTimerExpiredEventConsumer() {
        mEBF.UnsubscribeConsumer(this);
    }

    void HandleEvent(const CEBFTimerExpiredEvent&) {
        EBF_LOG_DEBUG_NA(
            "Thread pool timout expired, try to reduce thread pool size");
        mParent.ReduceThreadPool();
    }

protected:
    IEBFramework& mEBF;
    CEBFAsyncTaskProcessor& mParent;
};

class CEBFAnyAsyncTaskPendingEventConsumer
    : public IEBFAsyncTaskPendingEventConsumer {
public:
    CEBFAnyAsyncTaskPendingEventConsumer(IEBFramework& aEBF,
                                         CEBFAsyncTaskProcessor& aParent)
        : IEBFAsyncTaskPendingEventConsumer(""), mEBF(aEBF), mParent(aParent) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CEBFAnyAsyncTaskPendingEventConsumer() {
        mEBF.UnsubscribeConsumer(this);
    }

    void HandleEvent(const CEBFAsyncTaskPendingEvent& aEvent) {
        EBF_LOG_DEBUG("Async task %s ready, try to run it",
                      aEvent.Name().c_str());
        mParent.RunPendingTask();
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

    void HandleEvent(const CEBFAsyncTaskCompletedEvent& aEvent) {
        EBF_LOG_DEBUG("An async task %s completed, try to run a new one",
                      aEvent.Name().c_str());
        mParent.EnqueueNextTask();
    }

protected:
    IEBFramework& mEBF;
    CEBFAsyncTaskProcessor& mParent;
};

class CEBFThreadRunEventConsumer : public IEBFServiceEventConsumer {
public:
    CEBFThreadRunEventConsumer(IEBFramework& aEBF,
                               CEBFAsyncTaskProcessor& aParent)
        : mEBF(aEBF), mParent(aParent) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CEBFThreadRunEventConsumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CEBFServiceEvent& aEvent) {
        if (aEvent.Data() == EEBFServiceEventThreadRun) {
            if (mEBF.IsTimerActive(THREAD_POOL_TIMER_NAME)) {
                // New task came, stop pool thread timer
                mEBF.StopTimer(THREAD_POOL_TIMER_NAME);
            }
        }
    }

protected:
    IEBFramework& mEBF;
    CEBFAsyncTaskProcessor& mParent;
};

class CEBFThreadFreeEventConsumer : public IEBFServiceEventConsumer {
public:
    CEBFThreadFreeEventConsumer(IEBFramework& aEBF,
                                CEBFAsyncTaskProcessor& aParent)
        : mEBF(aEBF), mParent(aParent) {
        mEBF.SubscribeConsumer(this);
    }
    virtual ~CEBFThreadFreeEventConsumer() { mEBF.UnsubscribeConsumer(this); }

    void HandleEvent(const CEBFServiceEvent& aEvent) {
        if (aEvent.Data() == EEBFServiceEventThreadFree) {
            if (!mEBF.IsTimerActive(THREAD_POOL_TIMER_NAME)) {
                // Decrease pool thread after timeout if no more tasks will come
                mEBF.StartTimer(THREAD_POOL_TIMER_NAME, THREAD_POOL_TIMEOUT_MS,
                                1);
            }
        }
    }

protected:
    IEBFramework& mEBF;
    CEBFAsyncTaskProcessor& mParent;
};

shared_ptr<IEBFAsyncTaskEvent> IEBFAsyncTask::GetResult(
    EEBFResult aResult) const {
    return make_shared<CEBFAsyncTaskCompletedEvent>(Name(), aResult);
}

CEBFAsyncTaskProcessor::CEBFAsyncTaskProcessor(CEBFramework& aEBF)
    : IEBFAsyncTaskProcessor(aEBF)
    , mFramework(aEBF)
    , mHWCoreCount(thread::hardware_concurrency())
    , mMaxThreadsCount((mHWCoreCount >= THREAD_POOL_ABSOLUTE_MAX_SIZE)
                           ? THREAD_POOL_ABSOLUTE_MAX_SIZE
                       : (mHWCoreCount > 0) ? mHWCoreCount
                                            : THREAD_POOL_MAX_SIZE)
    , mAnyAsyncTaskPendingEventConsumer(
          new CEBFAnyAsyncTaskPendingEventConsumer(aEBF, *this))
    , mAnyAsyncTaskCompletedEventConsumer(
          new CEBFAnyAsyncTaskCompletedEventConsumer(aEBF, *this))
    , mThreadPoolTimerExpiredEventConsumer(
          new CEBFThreadPoolTimerExpiredEventConsumer(aEBF, *this))
    , mThreadRunEventConsumer(new CEBFThreadRunEventConsumer(aEBF, *this))
    , mThreadFreeEventConsumer(new CEBFThreadFreeEventConsumer(aEBF, *this)) {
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
    lock_guard<mutex> lock(mAsyncTaskMtx);
    (void)lock;

    if (find_if(mPendingAsyncTask.cbegin(), mPendingAsyncTask.cend(),
                [&](const std::shared_ptr<IEBFAsyncTask>& aItem) {
                    return *aItem == *aTask;
                }) != mPendingAsyncTask.cend() ||
        find_if(mActiveAsyncTask.cbegin(), mActiveAsyncTask.cend(),
                [&](const std::shared_ptr<CEBFAsyncTaskThread>& aItem) {
                    return *aItem == *aTask;
                }) != mActiveAsyncTask.cend()) {
        ret = EEBFResAlreadyExists;
        EBF_LOG_WARNING("%s async task already exists!", aTask->Name().c_str());
    } else {
        auto it = mPendingAsyncTask.begin();

        // Insert task according to its priority
        while (it != mPendingAsyncTask.end() &&
               (int)(*it)->Priority() <= (int)aTask->Priority()) {
            ++it;
        }
        mPendingAsyncTask.insert(it, aTask);
        dynamic_cast<CEBFramework&>(mEBF).NotifyAsyncTaskPending(aTask->Name(),
                                                                 ret);
        EBF_LOG_DEBUG("%s async task is now pending to run",
                      aTask->Name().c_str());

        // Try to run it
        enqueueNextTask();

        // Check whether the task run or not
        if (find_if(mActiveAsyncTask.cbegin(), mActiveAsyncTask.cend(),
                    [&](const std::shared_ptr<CEBFAsyncTaskThread>& aItem) {
                        return *aItem == *aTask;
                    }) == mActiveAsyncTask.cend()) {
            if (find_if(mPendingAsyncTask.cbegin(), mPendingAsyncTask.cend(),
                        [&](const std::shared_ptr<IEBFAsyncTask>& aItem) {
                            return *aItem == *aTask;
                        }) == mPendingAsyncTask.cend()) {
                // Task was removed as low priority
                ret = EEBFResBusy;
            } else {
                // The task was not enqueued
                ret = EEBFResPending;
            }
        }
    }

    return ret;
}

void CEBFAsyncTaskProcessor::ReduceThreadPool() {
    uint32_t normThreadPoolSize =
        (mHWCoreCount >= THREAD_POOL_ABSOLUTE_MAX_SIZE)
            ? THREAD_POOL_ABSOLUTE_MAX_SIZE
        : (mHWCoreCount > 0) ? mHWCoreCount
                             : THREAD_POOL_MAX_SIZE;
    lock_guard<mutex> lock(mAsyncTaskMtx);
    (void)lock;

    EBF_LOG_DEBUG("Try to reduce pool thread from %d to %d",
                  mActiveAsyncTask.size(), normThreadPoolSize);
    for (auto it = mActiveAsyncTask.begin();
         mActiveAsyncTask.size() > normThreadPoolSize &&
         it != mActiveAsyncTask.end();) {
        if ((*it)->State() == CEBFAsyncTaskThread::EATStateEmpty) {
            EBF_LOG_DEBUG_NA("Erase thread");
            it = mActiveAsyncTask.erase(it);
        } else {
            ++it;
        }
    }
}

void CEBFAsyncTaskProcessor::EnqueueNextTask() {
    lock_guard<mutex> lock(mAsyncTaskMtx);
    (void)lock;

    enqueueNextTask();
}

void CEBFAsyncTaskProcessor::RunPendingTask() {
    lock_guard<mutex> lock(mAsyncTaskMtx);
    auto it = find_if(mActiveAsyncTask.cbegin(), mActiveAsyncTask.cend(),
                      [](const std::shared_ptr<CEBFAsyncTaskThread>& aItem) {
                          return aItem->State() ==
                                 CEBFAsyncTaskThread::EATState::EATStatePending;
                      });
    (void)lock;

    if (it == mActiveAsyncTask.end()) {
        EBF_LOG_ERROR_NA("Cannot find enqueued to run async task!");
    } else {
        EBF_LOG_DEBUG("Run %s async task", (*it)->Name().c_str());
        (*it)->Exec();
    }
}

void CEBFAsyncTaskProcessor::enqueueNextTask() {
    bool enqueued = false;

    if (!mPendingAsyncTask.empty()) {
        auto task = mPendingAsyncTask.front();

        // Check for free thread
        for (auto& thread : mActiveAsyncTask) {
            if (CEBFAsyncTaskThread::EATStateEmpty == thread->State()) {
                enqueued = EEBFResOk == thread->Set(task);

                if (enqueued) {
                    EBF_LOG_DEBUG("%s async task is now enqueued to run",
                                  task->Name().c_str());
                    mPendingAsyncTask.pop_front();
                    break;
                }
            }
        }

        if (!enqueued) {
            // Add Immediately priority task anyway
            // also add in case thread pool is extendable
            if ((task->Priority() == EEBFTaskPriImmediately &&
                 mActiveAsyncTask.size() < THREAD_POOL_ABSOLUTE_MAX_SIZE) ||
                mActiveAsyncTask.size() < mMaxThreadsCount) {
                mActiveAsyncTask.emplace_back(
                    new CEBFAsyncTaskThread(mFramework));
                EEBFResult res = mActiveAsyncTask.back()->Set(task);
                if (EEBFResOk == res) {
                    EBF_LOG_DEBUG("%s async task is now enqueued to run",
                                  task->Name().c_str());
                    mPendingAsyncTask.pop_front();
                } else {
                    EBF_LOG_DEBUG("Cannot enqueue %s async task, result: ",
                                  task->Name().c_str(),
                                  StrEEBFResult[(int)res]);
                }
            } else {
                if (task->Priority() == EEBFTaskPriIfPossible) {
                    EBF_LOG_DEBUG(
                        "Cannot enqueue %s async task, remove it as lowest "
                        "priority",
                        task->Name().c_str());
                    mPendingAsyncTask.pop_front();
                } else {
                    EBF_LOG_DEBUG("Cannot enqueue %s async task, still pending",
                                  task->Name().c_str());
                }
            }
        }
    } else {
        EBF_LOG_DEBUG_NA("No more async task to run");
    }
}
