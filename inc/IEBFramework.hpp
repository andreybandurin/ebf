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

//#if defined(__WIN32) || defined(__WIN64)
//#define EBF_API __declspec(dllexport)
//#else
//#define EBF_API __attribute__((visibility("default")))
//#endif

#include <memory>

#include "EBFGeneral.hpp"

class IEBFEvent;
class IEBFEventProcessor;
class IEBFEventConsumer;
class IEBFTimerEventConsumer;
class IEBFLogger;

class IEBFramework {
protected:
    IEBFramework(uint32_t aMainloopTimeoutMs, uint32_t aWatchdogTimeoutMs)
        : mEBF(*this)
        , mMainloopTimeoutMs(aMainloopTimeoutMs)
        , mWatchdogTimeoutMs(aWatchdogTimeoutMs) {}

public:
    IEBFramework(const IEBFramework&) = delete;
    IEBFramework(IEBFramework&&) = delete;
    IEBFramework& operator=(const IEBFramework&) = delete;
    IEBFramework& operator=(IEBFramework&&) = delete;

    static IEBFramework* Create(uint32_t aMainloopTimeoutMs,
                                uint32_t aWatchdogTimeoutMs,
                                EEBFLogSeverity aDefaultSeverity);
    virtual ~IEBFramework() {}

public:
    /*
     * Mainloop management
     */
    virtual EEBFResult Run() = 0;
    virtual EEBFResult Pause() = 0;
    virtual EEBFResult Resume() = 0;
    virtual EEBFResult Abort() = 0;
    virtual EEBFResult Exit() = 0;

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
     */
    virtual void SendEvent(const IEBFEvent& aEvent) = 0;

    /*
     * Timers
     */
    virtual EEBFResult StartTimer(const char* aName, uint32_t aTimeoutMs,
                                  uint32_t aRepeat) = 0;
    virtual EEBFResult StopTimer(const char* aName) = 0;

    /*
     * Timer events consumers management
     */
    virtual EEBFResult SubscribeTimerConsumer(
        IEBFTimerEventConsumer* aConsumer) = 0;
    virtual EEBFResult UnsubscribeTimerConsumer(
        IEBFTimerEventConsumer* aConsumer) = 0;

protected:
    virtual EEBFResult init() = 0;

protected:
    IEBFramework& mEBF;
    const uint32_t mMainloopTimeoutMs;
    const uint32_t mWatchdogTimeoutMs;
};

#define TRACE_FUNC(ebf, comp) ebf.Logger().LogDebug(comp, "%s", __func__);
#define LOG_DEBUG(ebf, comp, fmt, ...) \
    ebf.Logger().LogDebug(comp, "%s: ##fmt", __func__, __VA_ARGS__);
#define LOG_DEBUG_NA(ebf, comp, fmt) \
    ebf.Logger().LogDebug(comp, "%s: ##fmt", __func__);
#define LOG_INFO(ebf, comp, fmt, ...) \
    ebf.Logger().LogInfo(comp, "%s: ##fmt", __func__, __VA_ARGS__);
#define LOG_INFO_NA(ebf, comp, fmt) \
    ebf.Logger().LogInfo(comp, "%s: ##fmt", __func__);
#define LOG_WARNING(ebf, comp, fmt, ...) \
    ebf.Logger().LogWarning(comp, "%s: ##fmt", __func__, __VA_ARGS__);
#define LOG_WARNING_NA(ebf, comp, fmt) \
    ebf.Logger().LogWarning(comp, "%s: ##fmt", __func__);
#define LOG_ERROR(ebf, comp, fmt, ...) \
    ebf.Logger().LogError(comp, "%s: ##fmt", __func__, __VA_ARGS__);
#define LOG_ERROR_NA(ebf, comp, fmt) \
    ebf.Logger().LogError(comp, "%s: ##fmt", __func__);
#define LOG_PANIC(ebf, comp, fmt, ...) \
    ebf.Logger().LogPanic(comp, "%s: ##fmt", __func__, __VA_ARGS__);
#define LOG_PANIC_NA(ebf, comp, fmt) \
    ebf.Logger().LogPanic(comp, "%s: ##fmt", __func__);

#endif /* IEBFRAMEWORK_HPP_ */
