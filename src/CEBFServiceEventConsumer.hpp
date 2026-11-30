/*****************************************************************
 * Project        GM MY21
 * (c) copyright  2017
 * Company        Harman International
 *                All rights reserved
 * Secrecy Level  STRICTLY CONFIDENTIAL
 ****************************************************************/

#ifndef CEBFSERVICEEVENTCONSUMER_HPP_
#define CEBFSERVICEEVENTCONSUMER_HPP_

#include "TEBFEvent.hpp"

enum EEBFServiceCommand : unsigned {
    EEBFServiceCommandNope = 0,
    EEBFServiceCommandExit,
    EEBFServiceCommandMax
};

EBF_DECLARE_DATA_EVENT(CEBFServiceEvent, IEBFServiceEventConsumer,
                       EEBFServiceCommand)

class IEBFramework;

class CEBFServiceEventConsumer : public IEBFServiceEventConsumer {
public:
    CEBFServiceEventConsumer(IEBFramework& aParent);
    virtual ~CEBFServiceEventConsumer();

    void HandleEvent(const CEBFServiceEvent&);

protected:
    IEBFramework& mEBF;
    static const char* StrEEBFServiceCommand[];
};

#endif /* CEBFSERVICEEVENTCONSUMER_HPP_ */
