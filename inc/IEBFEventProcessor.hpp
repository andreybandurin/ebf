/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#ifndef IEBFEVENTPROCESSOR_HPP_
#define IEBFEVENTPROCESSOR_HPP_

#include <memory>

#include "EBFGeneral.hpp"

class IEBFEvent;
class IEBFEventConsumer;

class IEBFEventProcessor {
public:
    IEBFEventProcessor() {}
    IEBFEventProcessor(const IEBFEventProcessor&) = delete;
    IEBFEventProcessor(IEBFEventProcessor&&) = delete;
    virtual ~IEBFEventProcessor() {}

    IEBFEventProcessor& operator=(const IEBFEventProcessor&) = delete;
    IEBFEventProcessor& operator=(IEBFEventProcessor&&) = delete;

    virtual EEBFResult init() = 0;
    virtual void Tick() = 0;
    virtual bool NothingToDo() const = 0;

    virtual EEBFResult SubscribeConsumer(IEBFEventConsumer*) = 0;
    virtual EEBFResult UnsubscribeConsumer(IEBFEventConsumer*) = 0;

    virtual void SendEvent(const IEBFEvent& aEvent) = 0;
};

#endif /* IEBFEVENTPROCESSOR_HPP_ */
