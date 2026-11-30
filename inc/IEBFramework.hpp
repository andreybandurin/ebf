/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#ifndef IEBFRAMEWORK_HPP_
#define IEBFRAMEWORK_HPP_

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
        : mEBF(*this),
          mMainloopTimeoutMs(aMainloopTimeoutMs),
          mWatchdogTimeoutMs(aWatchdogTimeoutMs) {}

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
    virtual EEBFResult StartTimer(uint32_t aTimeoutMs, uint32_t aRepeat,
                                  IEBFTimerEventConsumer* aConsumer) = 0;
    virtual EEBFResult StopTimer(IEBFTimerEventConsumer* aConsumer) = 0;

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
