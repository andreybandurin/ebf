/*****************************************************************************
 * CEBFWatchdog.cpp - EBF Watchdog implementation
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
#include <cstring>
#include <iostream>

#if defined(__unix__)
#include <signal.h>
#include <unistd.h>
#elif defined(_WIN32) || defined(_WIN64)
#include <windows.h>
#endif

#include "CEBFLogger.hpp"
#include "CEBFWatchdog.hpp"
#include "IEBFrameworkInternal.hpp"

using namespace std;

namespace ebf {

/* Keep native thread handle formatting independent of platform type. */
static string nativeThreadHandleToString(NativeThreadHandle aHandle) {
    stringstream ss;
    ss << aHandle;
    return ss.str();
}

CEBFWatcher::CEBFWatcher(IEBFrameworkInternal& aEBF, const string& aName,
                         uint32_t aTimeoutMs)
#ifndef EBF_CALL_WATCHDOG_DIRECTLY
    : IEBFTimerExpiredEventConsumer(string(WATCHER_PREFIX) + aName)
    , mEBF(aEBF)
#else
    : mEBF(aEBF)
#endif
    , mName(aName)
    , mTimerName(string(WATCHER_PREFIX) + aName)
    , mTimeoutMs(aTimeoutMs)
    , mIsWatched(false) {
    EBF_LOG_TRACE("New watcher %s created", mName.c_str());
}

CEBFWatcher::~CEBFWatcher() {
    AbortWatchedThread();
    EBF_LOG_TRACE("Watcher %s destroyed", mName.c_str());
}

EEBFResult CEBFWatcher::WatchMe() {
    EEBFResult ret = EEBFResOk;

    if (!mIsWatched) {
        /*
         * On Windows GetCurrentThread() is only a pseudo-handle. The platform
         * helper duplicates it so the watchdog thread can safely use it later.
         */
        NativeThreadHandle threadHandle = GetNativeHandle();

        if (threadHandle == NativeThreadHandle()) {
            EBF_LOG_ERROR("Cannot obtain native handle for watcher %s",
                          mName.c_str());
            ret = EEBFResIOError;
        } else {
#ifndef EBF_CALL_WATCHDOG_DIRECTLY
            ret = mEBF.SubscribeConsumer(this);
#endif
            if (ret == EEBFResOk) {
                /* Keep internal watchdog timers separate from application timers. */
                ret = mEBF.StartTimer(mTimerName.c_str(), mTimeoutMs, 1);
#ifndef EBF_CALL_WATCHDOG_DIRECTLY
                if (ret != EEBFResOk) {
                    mEBF.UnsubscribeConsumer(this);
                }
#endif
            }
            if (ret == EEBFResOk) {
                mWatchedThread = threadHandle;
                mIsWatched = true;
                EBF_LOG_TRACE(
                    "Watchdog %s activated, thread: %s", mName.c_str(),
                    nativeThreadHandleToString(mWatchedThread).c_str());
            } else {
                closeNativeThreadHandle(threadHandle);
            }
        }
    } else {
        ret = EEBFResAlreadyExists;
    }

    return ret;
}

void CEBFWatcher::CoolDown() {
    if (mIsWatched && isCurrentNativeThread(mWatchedThread)) {
        EBF_LOG_TRACE("Watchdog %s deactivated, thread: %s", mName.c_str(),
                      nativeThreadHandleToString(mWatchedThread).c_str());
(void)mEBF.StopTimer(mTimerName.c_str());
#ifndef EBF_CALL_WATCHDOG_DIRECTLY
        mEBF.UnsubscribeConsumer(this);
#endif
        mIsWatched = false;
        closeNativeThreadHandle(mWatchedThread);
        mWatchedThread = NativeThreadHandle();
    }
}

void CEBFWatcher::Unwatch() {
    if (mIsWatched) {
        EBF_LOG_TRACE("Watcher %s detached from thread %s", mName.c_str(),
                      nativeThreadHandleToString(mWatchedThread).c_str());
(void)mEBF.StopTimer(mTimerName.c_str());
#ifndef EBF_CALL_WATCHDOG_DIRECTLY
        mEBF.UnsubscribeConsumer(this);
#endif
        mIsWatched = false;
        closeNativeThreadHandle(mWatchedThread);
        mWatchedThread = NativeThreadHandle();
    }
}

void CEBFWatcher::AbortWatchedThread() {
    if (mIsWatched) {
        EBF_LOG_INFO("Kill %s thread: %s", mName.c_str(),
                     nativeThreadHandleToString(mWatchedThread).c_str());
(void)mEBF.StopTimer(mTimerName.c_str());
#ifndef EBF_CALL_WATCHDOG_DIRECTLY
        mEBF.UnsubscribeConsumer(this);
#endif
        mIsWatched = false;
        killWatchedThread(mWatchedThread);
        closeNativeThreadHandle(mWatchedThread);
        mWatchedThread = NativeThreadHandle();
        //        mEBF.NotifyWatchdogDone(mName);
    }
}

void CEBFWatcher::HandleEvent(const CEBFTimerExpiredEvent& aEvent) {
#ifdef EBF_CALL_WATCHDOG_DIRECTLY
    if (
#else
    if ((aEvent.Consumer() == nullptr || aEvent.Consumer() == this) &&
#endif
        mTimerName == aEvent.Name() && IsWatched()) {
        EBF_LOG_INFO("Watchdog %s timer expired", mName.c_str());

        /*
         * Defer the timeout action to the watchdog thread. It serializes
         * expiration handling with StartShutdown(), so a queued timeout
         * cannot kill a user thread after shutdown has been requested.
         */
        mEBF.NotifyWatchdogTimerExpired(mTimerName);
    }
}

#ifdef __unix__
NativeThreadHandle CEBFWatcher::GetNativeHandle() {
    return getCurrentNativeThreadHandle();
}

void CEBFWatcher::killWatchedThread(NativeThreadHandle aHandle) {
    struct sigaction actions;

    memset(&actions, 0, sizeof(actions));
    sigemptyset(&(actions.sa_mask));
    actions.sa_flags = 0;
    actions.sa_handler = threadExitHandler;
    sigaction(SIGUSR1, &actions, NULL);

    pthread_kill(aHandle, SIGUSR1);
    pthread_detach(aHandle);
}

void CEBFWatcher::threadExitHandler(int) {
    pthread_exit(0);
}
#elif defined(_WIN32) || defined(_WIN64)
NativeThreadHandle CEBFWatcher::GetNativeHandle() {
    return getCurrentNativeThreadHandle();
}

void CEBFWatcher::killWatchedThread(NativeThreadHandle aHandle) {
    ::TerminateThread(aHandle, static_cast<DWORD>(0));
}
#else
#error "Unsupported operating system"
#endif

IEBFWatchdog* IEBFWatchdog::Create(IEBFrameworkInternal& aEBF) {
    IEBFWatchdog* ret = nullptr;

    try {
        ret = new CEBFWatchdog(aEBF);
        if (ret) {
            auto res = ret->init();

            if (res != EEBFResOk) {
                delete ret;
                ret = nullptr;
            } else {
                LOG_DEBUG_NA(aEBF, EBF_COMPONENT_NAME,
                             "Watchdog created successfully");
            }
        }
    } catch (...) {
        delete ret;
        ret = nullptr;
    }

    return ret;
}

CEBFWatchdog::CEBFWatchdog(IEBFrameworkInternal& aEBF)
    : IEBFWatchdog(aEBF)
    , mQuit(false)
    , mShutdownPrepared(false)
    , mShutdownRequested(false)
    , mThreadExited(false) {
    EBF_TRACE_FUNC();
}

CEBFWatchdog::~CEBFWatchdog() {
    EBF_LOG_TRACE_NA("Closing...");
    if (mWatchThread) {
        mQuit = true;
        notify();
        if (mWatchThread->joinable()) {
            mWatchThread->join();
        }
    }
    EBF_LOG_TRACE_NA("Closed");
}

EEBFResult CEBFWatchdog::PrepareShutdown(uint32_t) {
    lock_guard<mutex> lockWatcher(mWatcherListMtx);
    (void)lockWatcher;

    /* Serialize with Watch() so no new watcher can appear after preparation. */
    mShutdownPrepared = true;

    return EEBFResOk;
}

EEBFResult CEBFWatchdog::StartShutdown() {
    /*
     * Serialize the transition with timeout processing. After this point the
     * watchdog must not terminate any thread; owners release their watchers
     * through CoolDown().
     */
    {
        lock_guard<mutex> lockWatcher(mWatcherListMtx);
        (void)lockWatcher;
        mShutdownRequested = true;
    }

    notify();

    return EEBFResOk;
}

EEBFResult CEBFWatchdog::WaitForShutdownComplete(
    shared_ptr<CEBFShutdownWaitContext> aContext) {
    EEBFResult ret = EEBFResOk;
    bool threadExited = false;

    if (!aContext) {
        ret = EEBFResInvalidArgument;
    } else {
        {
            lock_guard<mutex> lock(mShutdownMtx);
            (void)lock;

            threadExited = mThreadExited || !mWatchThread;
            if (!threadExited) {
                mShutdownWaitContext = aContext;
            }
        }

        if (threadExited) {
            aContext->SetResult(EEBFResOk);
        }
    }

    return ret;
}

EEBFResult CEBFWatchdog::FinalizeShutdown() {
    if (mWatchThread && mWatchThread->joinable()) {
        mWatchThread->join();
    }

    {
        lock_guard<mutex> lock(mShutdownMtx);
        (void)lock;
        mShutdownWaitContext.reset();
    }

    return EEBFResOk;
}

void CEBFWatchdog::NotifyOnPolicyChange(uint32_t) {
    /* Watchdog shutdown never forcefully terminates watched threads. */
}

EEBFResult CEBFWatchdog::Watch(const std::string& aName, uint32_t aTimeoutMs) {
    EEBFResult ret = EEBFResOk;

    if (EBF_NO_WATCHDOG == aTimeoutMs) {
        EBF_LOG_TRACE_NA("Timeout is EBF_NO_WATCHDOG, ignore");
    } else {
        lock_guard<mutex> lockWatcher(mWatcherListMtx);
        (void)lockWatcher;

        if (mShutdownPrepared) {
            ret = EEBFResInvalidState;
        } else {
            auto it = find_if(mWatcherList.begin(), mWatcherList.end(),
                              [&](CEBFWatcher& item) { return item == aName; });

            if (it == mWatcherList.cend()) {
                EBF_LOG_TRACE("No watcher %s found, create", aName.c_str());
                mWatcherList.emplace_back(mEBF, aName, aTimeoutMs);
                ret = mWatcherList.back().WatchMe();
            } else if (it->IsWatched()) {
                EBF_LOG_WARNING("Watcher %s already exists & active!",
                                aName.c_str());
                ret = EEBFResAlreadyExists;
            } else {
                EBF_LOG_TRACE("Watcher %s already exists, activate",
                              aName.c_str());
                ret = it->WatchMe();
            }
        }
    }

    return ret;
}

EEBFResult CEBFWatchdog::CoolDown(NativeThreadHandle aThread) {
    EEBFResult ret = EEBFResOk;
    const bool currentThread = (aThread == NativeThreadHandle());
    const string threadStr =
        currentThread ? string("current") : nativeThreadHandleToString(aThread);
    bool deactivated = false;

    {
        lock_guard<mutex> lockWatcher(mWatcherListMtx);
        (void)lockWatcher;
        auto it = find_if(
            mWatcherList.begin(), mWatcherList.end(), [&](CEBFWatcher& item) {
                return currentThread ? item.IsCurrentThread() : item == aThread;
            });

        if (it == mWatcherList.cend()) {
            EBF_LOG_ERROR("No watcher w/ thread %s is found!",
                          threadStr.c_str());
            ret = EEBFResNoEntity;
        } else if (!it->IsWatched()) {
            EBF_LOG_ERROR("Watcher %s (thread %s) is not active!",
                          it->Name().c_str(), threadStr.c_str());
        } else {
            EBF_LOG_TRACE("Watcher %s (thread %s) found, deactivate",
                          it->Name().c_str(), threadStr.c_str());
            it->CoolDown();
            deactivated = true;
        }
    }

    if (deactivated) {
        notify();
    }

    return ret;
}

EEBFResult CEBFWatchdog::CoolDown(const string& aName) {
    EEBFResult ret = EEBFResOk;
    bool deactivated = false;

    {
        lock_guard<mutex> lockWatcher(mWatcherListMtx);
        (void)lockWatcher;
        auto it = find_if(mWatcherList.begin(), mWatcherList.end(),
                          [&](CEBFWatcher& item) { return item == aName; });

        if (it == mWatcherList.cend()) {
            EBF_LOG_ERROR("No watcher %s is found!", aName.c_str());
            ret = EEBFResNoEntity;
        } else if (!it->IsWatched()) {
            EBF_LOG_ERROR("Watcher %s is not active!", aName.c_str());
        } else {
            EBF_LOG_TRACE("Watcher %s found, deactivate", aName.c_str());
            it->CoolDown();
            deactivated = true;
        }
    }

    if (deactivated) {
        notify();
    }

    return ret;
}

void CEBFWatchdog::NotifyWatchdogTimerExpired(const std::string& aName) {
    {
        lock_guard<mutex> lock(mExpiredTimerListMtx);
        (void)lock;

        mExpiredTimerList.push_back(aName);
    }
    notify();
}

void CEBFWatchdog::NotifyWatchdogDone(const std::string& aName) {
    {
        lock_guard<mutex> lock(mDoneTimerListMtx);
        (void)lock;

        mDoneTimerList.push_back(aName);
    }
    notify();
}

EEBFResult CEBFWatchdog::init() {
    EEBFResult ret = EEBFResOk;

    if (!mWatchThread && !mQuit) {
        EBF_LOG_DEBUG_NA("Initing...");
        mWatchThread = make_shared<thread>([this] { exec(); });

        if (mWatchThread) {
            EBF_LOG_DEBUG_NA("Successfully initied");
            notify();
        } else {
            ret = EEBFResNoMemory;
            EBF_LOG_ERROR_NA("Cannot create watchdog: no memory!");
        }
    } else {
        ret = EEBFResInvalidState;
        EBF_LOG_ERROR_NA(
            "Either the watchdog already initialized or is closing!");
    }

    return ret;
}

void CEBFWatchdog::exec() {
    EBF_LOG_DEBUG_NA("Worker thread initied");

    while (!mQuit) {
        list<string> expiredTimers;
        list<string> doneTimers;

        /*
         * Detach pending notifications before touching the watcher registry.
         * The watchdog must never sleep while holding mWatcherListMtx:
         * CoolDown() needs that mutex to release a watched worker.
         */
        {
            lock_guard<mutex> lock(mExpiredTimerListMtx);
            (void)lock;
            expiredTimers.swap(mExpiredTimerList);
        }
        {
            lock_guard<mutex> lock(mDoneTimerListMtx);
            (void)lock;
            doneTimers.swap(mDoneTimerList);
        }

        {
            lock_guard<mutex> lockWatcher(mWatcherListMtx);
            (void)lockWatcher;

            /*
             * Once shutdown is requested, timeout handling is disabled.
             * Shutdown must not kill user threads through the watchdog path.
             * Timer notifications already queued are discarded in this case.
             */
            if (!mShutdownPrepared) {
                for (const auto& expired : expiredTimers) {
                    auto it = find_if(mWatcherList.begin(), mWatcherList.end(),
                                      [&](CEBFWatcher& watcher) {
                                          return watcher.IsTimer(expired);
                                      });

                    if (it != mWatcherList.end()) {
                        it->AbortWatchedThread();
                    }
                }
            }

            for (const auto& done : doneTimers) {
                auto it = find_if(
                    mWatcherList.begin(), mWatcherList.end(),
                    [&](CEBFWatcher& watcher) { return watcher == done; });
                if (it != mWatcherList.end()) {
                    // A done notification must release the watch without
                    // aborting a thread that may have been detached.
                    it->Unwatch();
                    mWatcherList.erase(it);
                }
            }

            if (mShutdownRequested) {
                const bool activeWatcher =
                    find_if(mWatcherList.begin(), mWatcherList.end(),
                            [](const CEBFWatcher& watcher) {
                                return watcher.IsWatched();
                            }) != mWatcherList.end();

                if (!activeWatcher) {
                    mQuit = true;
                }
            }
        }

        if (!mQuit) {
            unique_lock<mutex> lockSleep(mSleepMtx);
            mSleepCnd.wait(lockSleep, [this]() { return mSleep || mQuit; });
            mSleep = false;
        }
    }

    EBF_LOG_DEBUG_NA("Worker thread exited");

    shared_ptr<CEBFShutdownWaitContext> waitContext;
    {
        lock_guard<mutex> lock(mShutdownMtx);
        (void)lock;
        mThreadExited = true;
        waitContext = mShutdownWaitContext;
    }

    if (waitContext) {
        waitContext->SetResult(EEBFResOk);
    }
}

void CEBFWatchdog::notify() {
    unique_lock<mutex> lock(mSleepMtx);
    (void)lock;

    if (mWatchThread) {
        mSleep = true;
        mSleepCnd.notify_one();
    }
}

}  // namespace ebf
