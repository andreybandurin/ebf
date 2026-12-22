/*****************************************************************************
 * CEBFShutdownWaitContext.hpp - Shutdown participant completion context
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#ifndef CEBFSHUTDOWNWAITCONTEXT_HPP_
#define CEBFSHUTDOWNWAITCONTEXT_HPP_

#include <condition_variable>
#include <mutex>

#include "EBFGeneral.hpp"

/*
 * Shared completion state passed to a shutdown participant.
 *
 * The participant must update mResult while holding mMutex and notify
 * mCondition after publishing the result. EEBFResPending is the wait
 * predicate and therefore no separate completion flag is needed.
 */
class CEBFShutdownWaitContext {
public:
    std::mutex mMutex;
    std::condition_variable mCondition;
    EEBFResult mResult = EEBFResPending;
};

#endif /* CEBFSHUTDOWNWAITCONTEXT_HPP_ */
