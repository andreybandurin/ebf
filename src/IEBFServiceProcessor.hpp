/*****************************************************************************
 * IEBFServiceProcessor.hpp - Internal service processor interface
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#ifndef IEBFSERVICEPROCESSOR_HPP_
#define IEBFSERVICEPROCESSOR_HPP_

#include "IEBFFrameworkInternal.hpp"

namespace ebf {

class IEBFShutdownParticipant;

/*
 * Internal service processor facade. The concrete CServiceProcessor owns the
 * service-event consumer and coordinates the registered shutdown participants.
 */
class IEBFServiceProcessor {
public:
    explicit IEBFServiceProcessor(IEBFFrameworkInternal& aEBF) : mEBF(aEBF) {}
    IEBFServiceProcessor(const IEBFServiceProcessor&) = delete;
    IEBFServiceProcessor(IEBFServiceProcessor&&) = delete;
    IEBFServiceProcessor& operator=(const IEBFServiceProcessor&) = delete;
    IEBFServiceProcessor& operator=(IEBFServiceProcessor&&) = delete;
    virtual ~IEBFServiceProcessor() = default;

    virtual EEBFResult Init() { return mEBF.InitServiceProcessor(); }
    virtual EEBFResult RegisterShutdownParticipant(
        IEBFShutdownParticipant* aParticipant) {
        return mEBF.RegisterShutdownParticipant(aParticipant);
    }
    virtual bool HasShutdownParticipants() const {
        return mEBF.HasShutdownParticipants();
    }

protected:
    IEBFFrameworkInternal& mEBF;
};

}  // namespace ebf

#endif /* IEBFSERVICEPROCESSOR_HPP_ */
