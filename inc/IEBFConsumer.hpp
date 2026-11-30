/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#ifndef IEBFCONSUMER_HPP_
#define IEBFCONSUMER_HPP_

#include <memory>

class IEBFEvent;

class IEBFEventConsumer {
public:
    IEBFEventConsumer() {}
    virtual ~IEBFEventConsumer() {}

    IEBFEventConsumer(IEBFEventConsumer const&) = default;
    IEBFEventConsumer(IEBFEventConsumer&&) = default;
    IEBFEventConsumer& operator=(IEBFEventConsumer const&) { return *this; }
    IEBFEventConsumer& operator=(IEBFEventConsumer&&) { return *this; }

    virtual void HandleEvent(const IEBFEvent&) = 0;
    virtual const std::string& Type() const = 0;
};

#endif /* IEBFCONSUMER_HPP_ */
