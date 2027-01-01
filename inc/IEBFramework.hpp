/******************************************************************************
 * IEBFFramework.hpp - Event-Based Framework interface class & factory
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

#ifndef IEBFRAMEWORK_HPP_
#define IEBFRAMEWORK_HPP_

#include <memory>

#include "EBFGeneral.hpp"

namespace ebf {

class IEBFEvent;
class IEBFEventProcessor;
class IEBFEventConsumer;
class IEBFLogger;
class IEBFAsyncTask;

class EBF_EXPORT IEBFramework {
protected:
    IEBFramework(uint32_t aDefaultMainloopTimeoutMs,
                 uint32_t aDefaultMainloopWatchdogTimeoutMs)
        : mEBF(*this)
        , mDefaultMainloopTimeoutMs(aDefaultMainloopTimeoutMs)
        , mDefaultMainloopWatchdogTimeoutMs(aDefaultMainloopWatchdogTimeoutMs) {
    }

public:
    IEBFramework(const IEBFramework&) = delete;
    IEBFramework(IEBFramework&&) = delete;
    IEBFramework& operator=(const IEBFramework&) = delete;
    IEBFramework& operator=(IEBFramework&&) = delete;

    static IEBFramework* Create();
    static IEBFramework* Create(
        uint32_t aDefaultMainloopTimeoutMs, uint32_t aDefaultWatchdogTimeoutMs,
        EEBFLogSeverity aDefaultSeverity = EEBFLogSeverityInfo);
    virtual ~IEBFramework() = default;

public:
    /*
     * Mainloop management
     */
    virtual bool NothingToDo() const = 0;
    virtual EEBFResult Run() = 0;
    virtual EEBFResult Run(uint32_t aMainloopTimeoutMs) = 0;
    virtual EEBFResult Pause() = 0;
    virtual EEBFResult Resume() = 0;
    virtual EEBFResult Abort() = 0;
    virtual EEBFResult Exit() = 0;

    /*
     * Start coordinated shutdown.
     * Calls from Run() or an AsyncTask worker return EEBFResPending without
     * waiting. Calls from other threads wait for completion and return the
     * final shutdown result.
     */
    virtual EEBFResult Shutdown(uint32_t aPolicy = EBF_SF_NONE) = 0;

    /*
     * Logger
     */
    virtual const IEBFLogger& Logger() const = 0;
    virtual IEBFLogger& Logger() = 0;

    /*
     * Event consumers management
     */
    virtual EEBFResult SubscribeConsumer(IEBFEventConsumer* aConsumer) = 0;
    virtual EEBFResult UnsubscribeConsumer(IEBFEventConsumer* aConsumer) = 0;

    /*
     * Events
     * SendEvent() clones and queues the event. EEBFResOk means that the
     * event was accepted for asynchronous processing; EEBFResInvalidState
     * means that the framework is not accepting events (for example, during
     * shutdown).
     */
    virtual EEBFResult SendEvent(const IEBFEvent& aEvent) = 0;

    /*
     * Timers
     */
    virtual EEBFResult StartTimer(const char* aName, uint32_t aTimeoutMs,
                                  int32_t aRepeat) = 0;
    virtual EEBFResult RestartTimer(const char* aName, uint32_t aTimeoutMs,
                                    int32_t aRepeat) = 0;
    virtual bool IsTimerActive(const char* aName) const = 0;
    virtual EEBFResult StopTimer(const char* aName) = 0;

    /*
     * Async Tasks
     */
    virtual EEBFResult ExecAsyncTask(const IEBFAsyncTask& aTask) = 0;

protected:
    virtual EEBFResult init() = 0;

protected:
    IEBFramework& mEBF;
    const uint32_t mDefaultMainloopTimeoutMs;
    const uint32_t mDefaultMainloopWatchdogTimeoutMs;
};

}  // namespace ebf

#endif /* IEBFRAMEWORK_HPP_ */
