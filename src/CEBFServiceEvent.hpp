#ifndef CEBFSERVICEEVENT_H
#define CEBFSERVICEEVENT_H

#include "TEBFEvent.hpp"

namespace ebf {

enum EEBFServiceEvent : unsigned {
    EEBFServiceEventCmdNope = 0,
    EEBFServiceEventCmdPause,
    EEBFServiceEventCmdResume,
    EEBFServiceEventCmdExit,
    EEBFServiceEventThreadRun,
    EEBFServiceEventThreadFree,
    EEBFServiceEventMax
};

EBF_DECLARE_DATA_EVENT(CEBFServiceEvent, IEBFServiceEventConsumer,
                       EEBFServiceEvent)

}  // namespace ebf

#endif  // CEBFSERVICEEVENT_H
