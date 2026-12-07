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

//#include <string.h>
#include <algorithm>
#include <iostream>

#if defined(__unix__)
#include <signal.h>
#include <unistd.h>
#elif defined(_WIN32) || defined(_WIN64)
#include <Processthreadsapi.h>
#endif

#include "CEBFLogger.hpp"
#include "CEBFWatchdog.hpp"
#include "CEBFramework.hpp"

using namespace std;

::std::string to_string(native_handle_type aVal) {
    stringstream ss;
    ss << aVal;
    return ss.str();
}

CEBFWatcher::CEBFWatcher(CEBFramework& aEBF, uint32_t aTimeoutMs)
#ifndef EBF_CALL_WATCHDOG_DIRECTLY
    : CEBFWDTimerExpiredEventConsumer(ConstructName())
    , mEBF(aEBF)
#else
    : mEBF(aEBF)
#endif
    , mName(ConstructName())
    , mTimeoutMs(aTimeoutMs)
    , mIsWatched(false) {
    EBF_LOG_DEBUG("New watcher %s created", mName.c_str());
}

CEBFWatcher::~CEBFWatcher() {
    AbortWatchedThread();
    EBF_LOG_DEBUG("Watcher %s destroyed", mName.c_str());
}

string CEBFWatcher::ConstructName() {
    stringstream ss;

    ss << GetNativeHandle();
    return ss.str();
}

void CEBFWatcher::WatchMe() {
    if (!mIsWatched) {
        mIsWatched = true;
        mWatchedThread = GetNativeHandle();
        mEBF.SubscribeConsumer(this);
        EBF_LOG_DEBUG("Watchdog %s activated, thread: %s", mName.c_str(),
                      to_string(mWatchedThread).c_str());
    }
}

void CEBFWatcher::CoolDown() {
    if (mIsWatched && mWatchedThread == GetNativeHandle()) {
        EBF_LOG_DEBUG("Watchdog %s desactivated, thread: %p", mName.c_str(),
                      to_string(mWatchedThread).c_str());
        mEBF.UnsubscribeConsumer(this);
        mIsWatched = false;
        mWatchedThread = static_cast<native_handle_type>(0);
    }
}

void CEBFWatcher::AbortWatchedThread() {
    if (mIsWatched) {
        EBF_LOG_INFO("Kill %s thread: %p", mName.c_str(), to_string(mWatchedThread).c_str());
        mEBF.UnsubscribeConsumer(this);
        mIsWatched = false;
        killWatchedThread(mWatchedThread);
        mWatchedThread = static_cast<native_handle_type>(0);
        mEBF.Watchdog().HandleWatcherDone(mName);
    }
}

void CEBFWatcher::HandleEvent(const CEBFWDTimerExpiredEvent& aEvent) {
    if ((aEvent.Consumer() == nullptr || aEvent.Consumer() == this) &&
        mName == aEvent.Name() && IsWatched()) {
        EBF_LOG_INFO("Watchdog %s timer expired", mName.c_str());
        AbortWatchedThread();
    }
}

#ifdef __unix__
native_handle_type CEBFWatcher::GetNativeHandle() {
    return pthread_self();
}

void CEBFWatcher::killWatchedThread(native_handle_type aHandle) {
    struct sigaction actions;

    memset(&actions, 0, sizeof(actions));
    sigemptyset(&(actions.sa_mask));
    actions.sa_flags = 0;
    actions.sa_handler = thread_exit_handler;
    sigaction(SIGUSR1, &actions, NULL);

    pthread_kill(aHandle, SIGUSR1);
    pthread_detach(aHandle);
}

void CEBFWatcher::thread_exit_handler(int) {
    pthread_exit(0);
}
#elif defined(_WIN32) || defined(_WIN64)
native_handle_type CEBFWatcher::GetNativeHandle() {
    return static_cast<native_handle_type>(::GetCurrentThread());
}

void CEBFWatcher::killWatchedThread(native_handle_type aHandle) {
    ::TerminateThread(static_cast<HANDLE>(aHandle), static_cast<DWORD>(0));
}
#else
#error "Unsupported operating system"
#endif

#ifdef EBF_CALL_WATCHDOG_DIRECTLY
void CEBFWatcher::HandleEvent(const CEBFWDTimerExpiredEvent& aEvent) {
    if (aEvent.Name() == mName) {
        mEBF.Watchdog().HandleTimerExpired(mName);
    }
}
#endif

CEBFWatchdog::CEBFWatchdog(CEBFramework& aEBF, uint32_t aMainThreadTimeoutMs)
    : mEBF(aEBF)
    , mQuit(false)
    , mMainThreadTimeoutMs(aMainThreadTimeoutMs)
    ,
#ifndef EBF_DO_NOT_KILL_MAIN_THREAD
    mMainThread(CEBFWatcher::GetNativeHandle())
#endif
{
    EBF_TRACE_FUNC();
}

CEBFWatchdog::~CEBFWatchdog() {
    if (mWatchThread) {
        EBF_LOG_INFO_NA("Destroing the worker thread...");
        mQuit = true;
        notify();
        mWatchThread->join();
    }

    EBF_TRACE_FUNC();
}

EEBFResult CEBFWatchdog::Init() {
    EEBFResult ret = EEBFResOk;

    if (!mWatchThread && !mQuit) {
        EBF_LOG_INFO_NA("Initing the worker thread...");
        mWatchThread = make_shared<thread>(CEBFWatchdog::exec, this);

        if (mWatchThread) {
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

EEBFResult CEBFWatchdog::WatchMe(uint32_t aTimeoutMs) {
    EEBFResult ret = EEBFResOk;

    if (EBF_NO_WATCHDOG == aTimeoutMs) {
        EBF_LOG_DEBUG_NA("Timeout is EBF_NO_WATCHDOG, ignore");
    } else {
        auto name = CEBFWatcher::ConstructName();
        lock_guard<mutex> lockWatcher(mWatcherListMtx);
        (void)lockWatcher;
        auto it =
            find_if(mWatcherList.begin(), mWatcherList.end(),
                    [&](CEBFWatcher& item) { return item == name; });

        if (it == mWatcherList.cend()) {
            EBF_LOG_DEBUG("No watcher %s found, create", name.c_str());
            mWatcherList.emplace_back(mEBF, aTimeoutMs);
            mWatcherList.back().WatchMe();
        } else if (it->IsWatched()) {
            EBF_LOG_WARNING("Watcher %s already exists & active!",
                            name.c_str());
        } else {
            EBF_LOG_DEBUG("Watcher %s already exists, activate",
                          name.c_str());
            it->WatchMe();
        }
    }

    return ret;
}

EEBFResult CEBFWatchdog::CoolDown(native_handle_type aThread) {
    EEBFResult ret = EEBFResOk;
    native_handle_type thread = ((native_handle_type)0 == aThread) ? CEBFWatcher::GetNativeHandle() : aThread;
    const auto* name = to_string(thread).c_str();
    lock_guard<mutex> lockWatcher(mWatcherListMtx);
    (void)lockWatcher;
    auto it = find_if(mWatcherList.begin(), mWatcherList.end(),
                      [&](CEBFWatcher& item) { return item == thread; });

    if (it == mWatcherList.cend()) {
        EBF_LOG_WARNING("No watcher %s is found!", name);
        ret = EEBFResNoEntity;
    } else if (!it->IsWatched()) {
        EBF_LOG_WARNING("Watcher %s is not active!", name);
    } else {
        EBF_LOG_DEBUG("Watcher %s found, deactivate", name);
        it->CoolDown();
    }

    return ret;
}

void CEBFWatchdog::HandleTimerExpired(const std::string& aName) {
    {
        lock_guard<mutex> lock(mExpiredTimerListMtx);
        (void)lock;

        mExpiredTimerList.push_back(aName);
    }
    notify();
}

void CEBFWatchdog::HandleWatcherDone(const std::string& aName) {
    {
        lock_guard<mutex> lock(mWatcherListMtx);
        (void)lock;

        mDoneTimerList.push_back(aName);
    }
    notify();
}

void CEBFWatchdog::exec(CEBFWatchdog* aThis) {
    aThis->doExec();
}

void CEBFWatchdog::doExec() {
    EBF_LOG_DEBUG_NA("Worker thread initied");
    while (!mQuit) {
        {
            lock_guard<mutex> lockWatcher(mWatcherListMtx);
            (void)lockWatcher;

            // Abort timed out threads
            {
                lock_guard<mutex> lockExpired(mExpiredTimerListMtx);
                (void)lockExpired;

                for (const auto& expired : mExpiredTimerList) {
                    auto it = find_if(mWatcherList.begin(), mWatcherList.end(),
                                      [&](CEBFWatcher& watcher) {
                                          return watcher == expired;
                                      });

                    if (it != mWatcherList.end()) {
                        it->AbortWatchedThread();
                    }
                }
            }

            // Erase done threads
            {
                lock_guard<mutex> lockDone(mDoneTimerListMtx);
                (void)lockDone;

                for (const auto& done : mDoneTimerList) {
                    mWatcherList.remove_if([&](CEBFWatcher& watcher) {
                                          return watcher == done;
                                      });
                }
            }

            {
                unique_lock<mutex> lockSleep(mSleepMtx);

                mSleepVar.wait(lockSleep, [this](){
                    return mSleep; });
            }
        }
        EBF_LOG_DEBUG_NA("Worker thread exited");
    }
}

void CEBFWatchdog::notify() {
    unique_lock<mutex> lock(mSleepMtx);
    (void)lock;

    if (mWatchThread) {
        mSleep = true;
        mSleepVar.notify_one();
    }
}
