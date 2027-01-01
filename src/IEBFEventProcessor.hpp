/******************************************************************************
 * IEBFEventProcessor.hpp - EBF Event processing interface class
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

#ifndef IEBFEVENTPROCESSOR_H
#define IEBFEVENTPROCESSOR_H

#include <memory>

#include "EBFGeneral.hpp"

namespace ebf {

class IEBFEvent;
class IEBFEventConsumer;
class CEBFShutdownWaitContext;
class IEBFTimerEventConsumer;
class IEBFrameworkInternal;

class IEBFEventProcessor {
protected:
    explicit IEBFEventProcessor(IEBFrameworkInternal& aEBF) : mEBF(aEBF) {}

public:
    static IEBFEventProcessor* Create(IEBFrameworkInternal& aEBF);
    IEBFEventProcessor(const IEBFEventProcessor&) = delete;
    IEBFEventProcessor(IEBFEventProcessor&&) = delete;
    virtual ~IEBFEventProcessor() = default;

    IEBFEventProcessor& operator=(const IEBFEventProcessor&) = delete;
    IEBFEventProcessor& operator=(IEBFEventProcessor&&) = delete;

    /*
     * Run() lifecycle notifications let the processor keep its lifetime
     * synchronized with the shutdown coordinator without owning a thread.
     */
    virtual EEBFResult NotifyRunThreadStarted() = 0;
    virtual std::shared_ptr<CEBFShutdownWaitContext>
    NotifyRunThreadExited() = 0;
    virtual std::shared_ptr<CEBFShutdownWaitContext> ForceRunThreadExited() = 0;

    virtual void Tick() = 0;
    virtual bool IsEventProcessingInProgress() const = 0;
    virtual bool NothingToDo() const = 0;

    virtual EEBFResult SubscribeConsumer(IEBFEventConsumer* aConsumer) = 0;
    virtual EEBFResult UnsubscribeConsumer(IEBFEventConsumer* aConsumer) = 0;

    virtual EEBFResult SendEvent(const IEBFEvent& aEvent) = 0;

protected:
    virtual EEBFResult init() = 0;

protected:
    IEBFrameworkInternal& mEBF;
};

}  // namespace ebf

#endif /* IEBFEVENTPROCESSOR_H */
