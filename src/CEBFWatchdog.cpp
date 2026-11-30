/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#include <string.h>
#include <iostream>

#ifdef _POSIX_VERSION
#include <signal.h>
#include <unistd.h>
#elif defined(_WIN32) || defined(_WIN64)
#include <Processthreadsapi.h>
#endif

#include "CEBFLogger.hpp"
#include "CEBFWatchdog.hpp"
#include "CEBFramework.hpp"

using namespace std;

char const* CEBFWatchdog::StrEWDState[] = {"EWDStateNotInited", "EWDStateIdle",
                                           "EWDStateWatch", "EWDStateClosing",
                                           "EWDStateMax"};

CEBFWatchdog::CEBFWatchdog(CEBFramework& aEBF, uint32_t aDefaultTimeoutMs)
    : mEBF(aEBF),
      mState(EWDStateNotInited),
      mDefaultTimeoutMs(aDefaultTimeoutMs),
      mTimeoutMs(aDefaultTimeoutMs),
      mSpuriousWakeup(true),
      mFeedbackSpuriousWakeup(true),
#ifdef EBF_DO_NOT_KILL_MAIN_THREAD
      mWorkThread(nullptr),
      mWorkSpuriousWakeup(true),
#endif
#ifdef EBF_DO_NOT_KILL_MAIN_THREAD
#endif
      mIgnoreLogged(false) {
    EBF_TRACE_FUNC();
    static_assert(
        sizeof(StrEWDState) / sizeof(StrEWDState[0]) == EWDStateMax + 1,
        "StrEWDState & EWDState size mismatch");
}

static void thread_exit_handler(int sig);

CEBFWatchdog::~CEBFWatchdog() {
    if (mWatchThread) {

        mState = EWDStateClosing;

        mSpuriousWakeup = false;
        mCondVar.notify_one();
        mWatchThread->join();

        delete mWatchThread;
        mWatchThread = nullptr;
    }

    EBF_TRACE_FUNC();
}

EEBFResult CEBFWatchdog::Init() {
    EEBFResult ret = EEBFResOk;
    EWDState old_state(mState);

    if (EWDStateNotInited == mState) {
        std::unique_lock<std::mutex> lock(mFeedbackMutex);

        assert(!mWatchThread);
        mFeedbackSpuriousWakeup = true;
        EBF_LOG_DEBUG_NA("Trying to init the watchdog...");
        mWatchThread = new std::thread(CEBFWatchdog::exec, this);

        if (mWatchThread) {

            while (mFeedbackSpuriousWakeup) {
                mFeedbackVar.wait(lock);
            }
        } else {
            ret = EEBFResNoMemory;
            EBF_LOG_ERROR_NA("Cannot create watchdog: no memory!");
        }
    } else {
        ret = EEBFResInvalidState;
        EBF_LOG_WARNING("Wrong state: %s!", StrEWDState[(int)old_state]);
    }

    EBF_LOG_DEBUG("State %s => %s, result: %s", StrEWDState[(int)old_state],
                  StrEWDState[(int)mState], StrEEBFResult[(int)ret]);

    return ret;
}

EEBFResult CEBFWatchdog::WatchMe() {
    return WatchMe(mDefaultTimeoutMs);
}

EEBFResult CEBFWatchdog::WatchMe(uint32_t aTimeoutMs) {
    EEBFResult ret = EEBFResOk;
    EWDState old_state(mState);

    if (EBF_NO_WATCHDOG == aTimeoutMs) {
        mTimeoutMs = aTimeoutMs;

        if (!mIgnoreLogged) {
            EBF_LOG_DEBUG_NA("Timeout is EBF_NO_WATCHDOG, ignore");
            mIgnoreLogged = true;
        }
    } else {

        if (EWDStateIdle == mState) {
            std::unique_lock<std::mutex> lock(mFeedbackMutex);

            mTimeoutMs = aTimeoutMs;
            mWatchedThread = getNativeHandle();
            EBF_LOG_DEBUG_NA("Trying to start watching...");

            mFeedbackSpuriousWakeup = true;
            mSpuriousWakeup = false;
            mCondVar.notify_one();

            while (mFeedbackSpuriousWakeup) {
                mFeedbackVar.wait(lock);
            }
        } else {
            ret = EEBFResInvalidState;
            EBF_LOG_WARNING("@rong state: %s!", StrEWDState[(int)old_state]);
        }

        EBF_LOG_DEBUG("State %s => %s, result: %s", StrEWDState[(int)old_state],
                      StrEWDState[(int)mState], StrEEBFResult[(int)ret]);
    }

    return ret;
}

EEBFResult CEBFWatchdog::CoolDown() {
    EEBFResult ret = EEBFResOk;
    EWDState old_state(mState);

    if (EBF_NO_WATCHDOG == mTimeoutMs) {
        if (!mIgnoreLogged) {
            EBF_LOG_DEBUG_NA("Timeout is EBF_NO_WATCHDOG, ignore");
            mIgnoreLogged = true;
        }
    } else {

        if (EWDStateWatch == mState) {
            std::unique_lock<std::mutex> lock(mFeedbackMutex);

            EBF_LOG_DEBUG_NA("Trying to stop watching...");

            mFeedbackSpuriousWakeup = true;
            mSpuriousWakeup = false;
            mCondVar.notify_one();

            while (mFeedbackSpuriousWakeup) {
                mFeedbackVar.wait(lock);
            }
        } else {
            ret = EEBFResInvalidState;
            EBF_LOG_WARNING(EBF_COMPONENT, "CEBFWatchdog::%s, wrong state: %s!",
                            __FUNCTION__, StrEWDState[(int)old_state]);
        }

        EBF_LOG_DEBUG(EBF_COMPONENT,
                      "CEBFWatchdog::%s, state %s => %s, result: %s",
                      __FUNCTION__, StrEWDState[(int)old_state],
                      StrEWDState[(int)mState], StrEEBFResult[(int)ret]);
    }

    return ret;
}

void CEBFWatchdog::exec(CEBFWatchdog* aThis) {
    do {
        cv_status status = cv_status::no_timeout;

        if (EWDStateNotInited == aThis->mState) {
            LOG_DEBUG(aThis->mEBF, EBF_COMPONENT, "State: %s",
                      StrEWDState[(int)aThis->mState]);
        } else if (EWDStateClosing == aThis->mState) {
            LOG_DEBUG(aThis->mEBF, EBF_COMPONENT, "State: %s",
                      StrEWDState[(int)aThis->mState]);
            break;
        } else if (EWDStateWatch == aThis->mState) {
            uint32_t timeout = aThis->mTimeoutMs;
            std::unique_lock<std::mutex> lock(aThis->mCondMutex);

            aThis->mStartTime = std::chrono::system_clock::now();
            aThis->EBF_LOG_DEBUG(
                EBF_COMPONENT,
                "CEBFWatchdog::%s, state: %s, start waiting for %d ms",
                __FUNCTION__, StrEWDState[(int)aThis->mState], timeout);

            aThis->mFeedbackMutex.lock();
            aThis->mFeedbackMutex.unlock();
            aThis->mSpuriousWakeup = true;
            aThis->mFeedbackSpuriousWakeup = false;
            aThis->mFeedbackVar.notify_one();

            while (aThis->mSpuriousWakeup) {
                uint32_t elapsed = 0;

                status = aThis->mCondVar.wait_for(
                    lock, std::chrono::milliseconds(timeout));
                elapsed =
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::system_clock::now() - aThis->mStartTime)
                        .count();

                if (timeout <= elapsed) {
                    status = std::cv_status::timeout;
                } else {
                    timeout -= elapsed;
                }
            }
        } else if (EWDStateIdle == aThis->mState) {
            std::unique_lock<std::mutex> lock(aThis->mCondMutex);

            aThis->EBF_LOG_DEBUG(EBF_COMPONENT, "CEBFWatchdog::%s, state: %s",
                                 __FUNCTION__, StrEWDState[(int)aThis->mState]);

            aThis->mFeedbackMutex.lock();
            aThis->mFeedbackMutex.unlock();
            aThis->mSpuriousWakeup = true;
            aThis->mFeedbackSpuriousWakeup = false;
            aThis->mFeedbackVar.notify_one();

            while (aThis->mSpuriousWakeup) {
                aThis->mCondVar.wait(lock);
            }
        } else {
            assert(0);
        }

        if (std::cv_status::no_timeout == status) {
            aThis->handleCondVarNotify();
        } else {
            aThis->handleTimeoutExpired();
        }

    } while (aThis->mState != EWDStateClosing);
}

void CEBFWatchdog::handleTimeoutExpired() {
    if (EWDStateWatch == mState) {
        if (mStartTime !=
            std::chrono::time_point<std::chrono::system_clock>()) {
            int32_t elapsed =
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now() - mStartTime)
                    .count();

            EBF_LOG_ERROR(
                EBF_COMPONENT,
                "CEBFWatchdog::%s: timeout expired! Elapsed time: %d ms",
                __FUNCTION__, elapsed);
        } else {
            EBF_LOG_WARNING(EBF_COMPONENT,
                            "CEBFWatchdog::%s, state: %s, timeout "
                            "expired but mStartTime is empty!",
                            __FUNCTION__, StrEWDState[(int)mState]);
        }

        mState = EWDStateIdle;
        killWatchedThread();
    } else if (mState != EWDStateClosing) {
        EBF_LOG_ERROR(EBF_COMPONENT,
                      "CEBFWatchdog::%s, state: %s and timeout expired!",
                      __FUNCTION__, StrEWDState[(int)mState]);

        mState = EWDStateIdle;
    }
}

void CEBFWatchdog::handleCondVarNotify() {
    if (EWDStateNotInited == mState) {
        EBF_LOG_DEBUG(EBF_COMPONENT, "CEBFWatchdog::%s, state: %s",
                      __FUNCTION__, StrEWDState[(int)mState]);
        mState = EWDStateIdle;
    } else if (EWDStateIdle == mState) {
        EBF_LOG_DEBUG(EBF_COMPONENT,
                      "CEBFWatchdog::%s, state: %s => EWDStateWatch",
                      __FUNCTION__, StrEWDState[(int)mState]);
        mState = EWDStateWatch;
    } else if (EWDStateWatch == mState) {
        if (mStartTime !=
            std::chrono::time_point<std::chrono::system_clock>()) {
            EBF_LOG_DEBUG(
                EBF_COMPONENT,
                "CEBFWatchdog::%s: operation completed, elapsed time: %d ms, "
                "state: %s => EWDStateIdle",
                __FUNCTION__,
                std::chrono::duration_cast<std::chrono::milliseconds>(
                    std::chrono::system_clock::now() - mStartTime)
                    .count(),
                StrEWDState[(int)mState]);
        } else {
            EBF_LOG_DEBUG(EBF_COMPONENT,
                          "CEBFWatchdog::%s: operation completed, "
                          "state: %s => EWDStateIdle",
                          __FUNCTION__, StrEWDState[(int)mState]);
        }

        mState = EWDStateIdle;
    } else if (EWDStateClosing == mState) {
        EBF_LOG_DEBUG(EBF_COMPONENT, "CEBFWatchdog::%s, state: %s",
                      __FUNCTION__, StrEWDState[(int)mState]);
    } else {
        EBF_LOG_ERROR(EBF_COMPONENT, "CEBFWatchdog::%s, state: %s",
                      __FUNCTION__, StrEWDState[(int)mState]);
        assert(0);
    }
}

#ifdef _POSIX_VERSION
std::native_handle_type CEBFWatchdog::getNativeHandle() {
    return pthread_self();
}

void CEBFWatchdog::killWatchedThread() {
    struct sigaction actions;

    memset(&actions, 0, sizeof(actions));
    sigemptyset(&(actions.sa_mask));
    actions.sa_flags = 0;
    actions.sa_handler = thread_exit_handler;
    sigaction(SIGUSR1, &actions, NULL);

    pthread_kill(mWatchedThread, SIGUSR1);
}

static void thread_exit_handler(int) {
    pthread_exit(0);
}
#elif defined(_WIN32) || defined(_WIN64)
std::native_handle_type CEBFWatchdog::getNativeHandle() {
    return (std::native_handle_type)(intptr_t)GetThreadId(mWatchedThread);
}

void CEBFWatchdog::killWatchedThread() {
    TerminateThread(mWatchedThread, 0);
}
#else
#endif
