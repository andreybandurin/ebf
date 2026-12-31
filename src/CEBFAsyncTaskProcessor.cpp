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
#include "IEBFAsyncTask.hpp"
#include "IEBFServiceProcessor.hpp"
#include "IEBFrameworkInternal.hpp"
#include "TEBFAsyncTaskEvent.hpp"
#include "TEBFTimerEvent.hpp"

namespace ebf {

using namespace std;

#define THREAD_POOL_TIMER_NAME "_EBF:ThreadPool"
#define THREAD_POOL_TIMEOUT_MS 3600000
#define THREAD_POOL_ABSOLUTE_MAX_SIZE 10
#define THREAD_POOL_MAX_SIZE 4

class CEBFThreadPoolTimerExpiredEventConsumer
    : public IEBFTimerExpiredEventConsumer {
public:
    CEBFThreadPoolTimerExpiredEventConsumer(IEBFrameworkInternal& aEBF,
                                            CEBFAsyncTaskProcessor& aParent)
        : IEBFTimerExpiredEventConsumer(THREAD_POOL_TIMER_NAME)
        , mEBF(aEBF)
        , mParent(aParent) {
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
    IEBFrameworkInternal& mEBF;
    CEBFAsyncTaskProcessor& mParent;
};

class CEBFAnyAsyncTaskCompletedEventConsumer
    : public IEBFAsyncTaskCompletedEventConsumer {
public:
    CEBFAnyAsyncTaskCompletedEventConsumer(IEBFrameworkInternal& aEBF,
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
    IEBFrameworkInternal& mEBF;
    CEBFAsyncTaskProcessor& mParent;
};

class CEBFThreadRunEventConsumer : public IEBFServiceEventConsumer {
public:
    CEBFThreadRunEventConsumer(IEBFrameworkInternal& aEBF,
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
    IEBFrameworkInternal& mEBF;
    CEBFAsyncTaskProcessor& mParent;
};

class CEBFThreadFreeEventConsumer : public IEBFServiceEventConsumer {
public:
    CEBFThreadFreeEventConsumer(IEBFrameworkInternal& aEBF,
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
    IEBFrameworkInternal& mEBF;
    CEBFAsyncTaskProcessor& mParent;
};

shared_ptr<IEBFAsyncTaskEvent> IEBFAsyncTask::GetResult(
    EEBFResult aResult) const {
    return make_shared<CEBFAsyncTaskCompletedEvent>(Name(), aResult);
}

IEBFAsyncTaskProcessor* IEBFAsyncTaskProcessor::Create(
    IEBFrameworkInternal& aEBF) {
    IEBFAsyncTaskProcessor* ret = nullptr;

    try {
        ret = new CEBFAsyncTaskProcessor(aEBF);
        if (ret) {
            auto res = ret->init();

            if (res != EEBFResOk) {
                delete ret;
                ret = nullptr;
            } else {
                LOG_DEBUG_NA(aEBF, EBF_COMPONENT_NAME,
                             "Async Task Processor created successfully");
            }
        }
    } catch (...) {
        delete ret;
        ret = nullptr;
    }

    return ret;
}

CEBFAsyncTaskProcessor::CEBFAsyncTaskProcessor(IEBFrameworkInternal& aEBF)
    : IEBFAsyncTaskProcessor(aEBF)
    , mHWCoreCount(thread::hardware_concurrency())
    , mMaxThreadsCount((mHWCoreCount >= THREAD_POOL_ABSOLUTE_MAX_SIZE)
                           ? THREAD_POOL_ABSOLUTE_MAX_SIZE
                       : (mHWCoreCount > 0) ? mHWCoreCount
                                            : THREAD_POOL_MAX_SIZE)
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
    WaitForDetachedTasks();
}

EEBFResult CEBFAsyncTaskProcessor::ExecAsyncTask(
    const std::shared_ptr<IEBFAsyncTask>& aTask) {
    EEBFResult ret = EEBFResOk;
    lock_guard<mutex> lock(mAsyncTaskMtx);
    (void)lock;

    if (mShutdownPrepared) {
        ret = EEBFResInvalidState;
    } else if (find_if(mPendingAsyncTask.cbegin(), mPendingAsyncTask.cend(),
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
        mEBF.NotifyAsyncTaskPending(aTask->Name(), ret);
        EBF_LOG_DEBUG("%s async task is now pending to run",
                      aTask->Name().c_str());

        // Try to run it. Track this task's admission explicitly because a
        // short task may finish and clear the worker's task pointer before
        // this method checks the worker and pending lists below.
        const bool taskAccepted = enqueueNextTask(aTask);

        if (taskAccepted) {
            ret = EEBFResOk;
        } else if (find(mPendingAsyncTask.cbegin(), mPendingAsyncTask.cend(),
                        aTask) != mPendingAsyncTask.cend()) {
            // The task remains queued and will be scheduled when a worker is
            // available.
            ret = EEBFResPending;
        } else {
            // The task was rejected (for example, as lowest priority).
            ret = EEBFResBusy;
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

    if (!mShutdownPrepared) {
        EBF_LOG_DEBUG("Try to reduce pool thread from %d to %d",
                      mActiveAsyncTask.size(), normThreadPoolSize);
        for (auto it = mActiveAsyncTask.begin();
             mActiveAsyncTask.size() > normThreadPoolSize &&
             it != mActiveAsyncTask.end();) {
            const CEBFAsyncTaskThread::EATState state = (*it)->State();
            if (state == CEBFAsyncTaskThread::EATStateEmpty ||
                state == CEBFAsyncTaskThread::EATStateFailed ||
                state == CEBFAsyncTaskThread::EATStateExited) {
                EBF_LOG_DEBUG_NA("Erase thread");
                it = mActiveAsyncTask.erase(it);
            } else {
                ++it;
            }
        }
    }
}

void CEBFAsyncTaskProcessor::EnqueueNextTask() {
    lock_guard<mutex> lock(mAsyncTaskMtx);
    (void)lock;
    enqueueNextTask();
}

void CEBFAsyncTaskProcessor::OnTaskCompleted() {
    {
        lock_guard<mutex> lock(mAsyncTaskMtx);
        (void)lock;

        // Schedule pending work directly; shutdown cannot depend on event
        // delivery.
        enqueueNextTask();

        if (mShutdownStarted && mPendingAsyncTask.empty()) {
            bool allWorkersIdle = true;
            for (const auto& worker : mActiveAsyncTask) {
                const CEBFAsyncTaskThread::EATState state = worker->State();
                if (state == CEBFAsyncTaskThread::EATStateRunning ||
                    state == CEBFAsyncTaskThread::EATStateActive) {
                    allWorkersIdle = false;
                    break;
                }
            }
            if (allWorkersIdle) {
                requestWorkerExit();
            }
        }
    }

    // The coordinator owns the wait; workers only publish aggregate completion.
    notifyShutdownCompletion();
}

void CEBFAsyncTaskProcessor::OnWorkerExited() {
    notifyShutdownCompletion();
}

EEBFResult CEBFAsyncTaskProcessor::PrepareShutdown(uint32_t aPolicy) {
    lock_guard<mutex> lock(mAsyncTaskMtx);
    (void)lock;
    mShutdownPrepared = true;
    mShutdownPolicy = aPolicy;
    return EEBFResOk;
}

EEBFResult CEBFAsyncTaskProcessor::StartShutdown() {
    uint32_t policy = EBF_SF_NONE;
    {
        lock_guard<mutex> lock(mAsyncTaskMtx);
        (void)lock;
        policy = mShutdownPolicy;
    }
    return applyShutdownPolicy(policy);
}

EEBFResult CEBFAsyncTaskProcessor::applyShutdownPolicy(uint32_t aPolicy) {
    lock_guard<mutex> shutdownLock(mShutdownMtx);
    (void)shutdownLock;

    EEBFResult ret = EEBFResOk;
    list<shared_ptr<IEBFAsyncTask>> cancelledTasks;
    list<shared_ptr<CEBFAsyncTaskThread>> workers;

    {
        lock_guard<mutex> lock(mAsyncTaskMtx);
        (void)lock;
        mShutdownStarted = true;
        mShutdownPolicy = aPolicy;
        workers = mActiveAsyncTask;
        if (aPolicy & EBF_SF_CANCEL_PENDING_ASYNC_TASK) {
            cancelledTasks.swap(mPendingAsyncTask);
        }
    }

    // Publish terminal notifications without holding the processor mutex.
    for (const auto& task : cancelledTasks) {
        mEBF.NotifyAsyncTaskCompleted(
            task->Name(),
            CEBFAsyncTaskCompletedEvent(task->Name(), EEBFResInvalidState));
    }

    for (const auto& worker : workers) {
        if (aPolicy & EBF_SF_CANCEL_PENDING_ASYNC_TASK) {
            (void)worker->CancelPending();
        }

        if (worker->State() == CEBFAsyncTaskThread::EATStateActive) {
            EEBFResult workerResult = EEBFResOk;
            if (aPolicy & EBF_SF_KILL_CANCELLED_ASYNC_TASK) {
                workerResult = worker->Kill();
            } else if (aPolicy & EBF_SF_CANCEL_RUNNING_ASYNC_TASK) {
                workerResult = worker->CancelRunning();
            }
            if (workerResult != EEBFResOk &&
                workerResult != EEBFResNotSupported && ret == EEBFResOk) {
                ret = workerResult;
            }
            if (aPolicy & EBF_SF_DETACH_CANCELLED_ASYNC_TASK) {
                EEBFResult detachResult = worker->Detach();
                if (detachResult != EEBFResOk && ret == EEBFResOk) {
                    ret = detachResult;
                }
            }
        }
    }

    {
        lock_guard<mutex> lock(mAsyncTaskMtx);
        (void)lock;
        if (mPendingAsyncTask.empty()) {
            requestWorkerExit();
        } else {
            // Without CANCEL_PENDING, pending work is drained before exit.
            enqueueNextTask();
        }
    }
    return ret;
}

EEBFResult CEBFAsyncTaskProcessor::WaitForShutdownComplete(
    shared_ptr<CEBFShutdownWaitContext> aContext) {
    EEBFResult ret = EEBFResOk;

    if (!aContext) {
        ret = EEBFResInvalidArgument;
    } else {
        {
            lock_guard<mutex> lock(mAsyncTaskMtx);
            (void)lock;

            if (mShutdownWaitContext) {
                ret = EEBFResAlreadyExists;
            } else {
                // Register the coordinator's context before checking workers.
                // A worker that exits concurrently will observe this context.
                mShutdownWaitContext = aContext;
            }
        }

        if (ret == EEBFResOk) {
            notifyShutdownCompletion();
        }
    }

    return ret;
}

EEBFResult CEBFAsyncTaskProcessor::FinalizeShutdown() {
    EEBFResult ret = EEBFResOk;
    list<shared_ptr<CEBFAsyncTaskThread>> workers;

    {
        lock_guard<mutex> lock(mAsyncTaskMtx);
        (void)lock;
        workers = mActiveAsyncTask;
    }

    // The coordinator reaches Finalize only after the aggregate context has
    // completed. Join normal workers here; detached workers remain independent.
    for (const auto& worker : workers) {
        if (!worker->IsDetached()) {
            worker->Join();
        }
    }

    {
        lock_guard<mutex> lock(mAsyncTaskMtx);
        (void)lock;
        mPendingAsyncTask.clear();
        mActiveAsyncTask.remove_if(
            [](const shared_ptr<CEBFAsyncTaskThread>& worker) {
                return !worker->IsDetached();
            });
        mShutdownWaitContext.reset();
    }

    return ret;
}

void CEBFAsyncTaskProcessor::WaitForDetachedTasks() {
    list<shared_ptr<CEBFAsyncTaskThread>> workers;
    {
        lock_guard<mutex> lock(mAsyncTaskMtx);
        (void)lock;
        workers = mActiveAsyncTask;
    }

    // Detached workers may continue while the framework object is alive.
    // Wait here before the framework starts destroying its owned components.
    for (const auto& worker : workers) {
        worker->WaitForExit();
        worker->Join();
    }

    {
        lock_guard<mutex> lock(mAsyncTaskMtx);
        (void)lock;
        mActiveAsyncTask.clear();
    }
}

void CEBFAsyncTaskProcessor::NotifyOnPolicyChange(uint32_t aNewPolicy) {
    (void)applyShutdownPolicy(aNewPolicy);
}

void CEBFAsyncTaskProcessor::requestWorkerExit() {
    for (const auto& worker : mActiveAsyncTask) {
        worker->RequestExit();
    }
}

/*
 * Called by the coordinator-facing registration path and by worker threads.
 * No participant-owned thread is needed: the final worker publishes the
 * completion result directly into the coordinator's shared wait context.
 */
void CEBFAsyncTaskProcessor::notifyShutdownCompletion() {
    shared_ptr<CEBFShutdownWaitContext> context;
    bool completed = false;

    {
        lock_guard<mutex> lock(mAsyncTaskMtx);
        (void)lock;

        if (mShutdownWaitContext && mPendingAsyncTask.empty()) {
            completed =
                find_if(mActiveAsyncTask.begin(), mActiveAsyncTask.end(),
                        [](const shared_ptr<CEBFAsyncTaskThread>& worker) {
                            return !worker->IsExited() && !worker->IsDetached();
                        }) == mActiveAsyncTask.end();

            if (completed) {
                context = mShutdownWaitContext;
            }
        }
    }

    if (context) {
        (void)context->SetResult(EEBFResOk);
    }
}

EEBFResult CEBFAsyncTaskProcessor::init() {
    EEBFResult ret = EEBFResOk;

    EBF_LOG_DEBUG_NA("Initied");

    return ret;
}

bool CEBFAsyncTaskProcessor::enqueueNextTask(
    const std::shared_ptr<IEBFAsyncTask>& aTrackedTask) {
    bool ret = false;

    // Do not schedule work between Prepare and Start; Start applies policy.
    if (!(mShutdownPrepared && !mShutdownStarted)) {
        bool enqueued = false;

        if (!mPendingAsyncTask.empty()) {
            // Check for a free worker thread.
            for (auto& thread : mActiveAsyncTask) {
                if (CEBFAsyncTaskThread::EATStateEmpty == thread->State()) {
                    const bool isTrackedTask =
                        aTrackedTask &&
                        mPendingAsyncTask.front() == aTrackedTask;
                    enqueued =
                        EEBFResOk == thread->Exec(mPendingAsyncTask.front());
                    if (enqueued) {
                        ret = isTrackedTask;
                        EBF_LOG_DEBUG("%s async task is now run",
                                      thread->Name().c_str());
                        mPendingAsyncTask.pop_front();
                        break;
                    }
                }
            }

            if (!enqueued) {
                auto& task = mPendingAsyncTask.front();

                // Add Immediately priority task anyway
                // also add in case thread pool is extendable
                const size_t workerCount = count_if(
                    mActiveAsyncTask.begin(), mActiveAsyncTask.end(),
                    [](const shared_ptr<CEBFAsyncTaskThread>& worker) {
                        return worker->State() !=
                                   CEBFAsyncTaskThread::EATStateFailed &&
                               worker->State() !=
                                   CEBFAsyncTaskThread::EATStateExited;
                    });
                if ((task->Priority() == EEBFTaskPriImmediately &&
                     workerCount < THREAD_POOL_ABSOLUTE_MAX_SIZE) ||
                    workerCount < mMaxThreadsCount) {
                    EEBFResult res = EEBFResOk;
                    const bool isTrackedTask =
                        aTrackedTask &&
                        mPendingAsyncTask.front() == aTrackedTask;

                    mActiveAsyncTask.emplace_back(
                        new CEBFAsyncTaskThread(mEBF, *this));
                    if (CEBFAsyncTaskThread::EATStateFailed ==
                        mActiveAsyncTask.back()->State()) {
                        // Cannot create thread, remove failed one.
                        mActiveAsyncTask.pop_back();
                        mEBF.NotifyAsyncTaskCompleted(
                            task->Name(), CEBFAsyncTaskCompletedEvent(
                                              task->Name(), EEBFResUnknown));
                    } else {
                        res = mActiveAsyncTask.back()->Exec(task);
                        if (EEBFResOk == res) {
                            ret = isTrackedTask;
                            EBF_LOG_DEBUG("%s async task is now run",
                                          task->Name().c_str());
                        } else {
                            EBF_LOG_DEBUG(
                                "Cannot run %s async task, result: %s, remove "
                                "it",
                                task->Name().c_str(), StrEEBFResult[(int)res]);
                            mActiveAsyncTask.pop_back();
                            mEBF.NotifyAsyncTaskCompleted(
                                task->Name(),
                                CEBFAsyncTaskCompletedEvent(task->Name(), res));
                        }
                    }
                    mPendingAsyncTask.pop_front();
                } else {
                    if (task->Priority() == EEBFTaskPriIfPossible) {
                        EBF_LOG_DEBUG(
                            "Cannot run %s async task, remove it as lowest "
                            "priority",
                            task->Name().c_str());
                        mPendingAsyncTask.pop_front();
                        mEBF.NotifyAsyncTaskCompleted(
                            task->Name(),
                            CEBFAsyncTaskCompletedEvent(task->Name(),
                                                        EEBFResLowPriority));
                    } else {
                        EBF_LOG_DEBUG("Cannot run %s async task, still pending",
                                      task->Name().c_str());
                    }
                }
            }
        } else {
            EBF_LOG_DEBUG_NA("No more async task to run");
        }
    }

    return ret;
}

}  // namespace ebf
