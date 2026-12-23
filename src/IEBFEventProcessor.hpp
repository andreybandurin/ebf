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

#include "IEBFFrameworkInternal.hpp"

namespace ebf {

class IEBFEvent;
class IEBFEventConsumer;
class IEBFTimerEventConsumer;

class IEBFEventProcessor {
public:
    IEBFEventProcessor(IEBFFrameworkInternal& aEBF) : mEBF(aEBF) {}
    IEBFEventProcessor(const IEBFEventProcessor&) = delete;
    IEBFEventProcessor(IEBFEventProcessor&&) = delete;
    virtual ~IEBFEventProcessor() = default;

    IEBFEventProcessor& operator=(const IEBFEventProcessor&) = delete;
    IEBFEventProcessor& operator=(IEBFEventProcessor&&) = delete;

    virtual void Tick() { mEBF.Tick(); }
    virtual bool IsEventProcessingInProgress() const {
        return mEBF.IsEventProcessingInProgress();
    }
    virtual bool NothingToDo() const { return mEBF.IsEventQueueEmpty(); }

    virtual EEBFResult SubscribeConsumer(IEBFEventConsumer* aConsumer) {
        return mEBF.SubscribeConsumer(aConsumer);
    }
    virtual EEBFResult UnsubscribeConsumer(IEBFEventConsumer* aConsumer) {
        return mEBF.UnsubscribeConsumer(aConsumer);
    }

    virtual void SendEvent(const IEBFEvent& aEvent) {
        mEBF.SendEvent(aEvent);
    }

protected:
    IEBFFrameworkInternal& mEBF;
};

}  // namespace ebf

#endif /* IEBFEVENTPROCESSOR_H */
