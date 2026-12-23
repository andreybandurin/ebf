/*****************************************************************************
 * IEBFShutdownIFace.hpp - Internal shutdown facade
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *****************************************************************************/

#ifndef IEBFSHUTDOWNIFACE_HPP_
#define IEBFSHUTDOWNIFACE_HPP_

#include "IFrameworkInternal.hpp"

namespace ebf {


/*
 * Shutdown control exposed between internal framework components.
 * The public IEBFramework API remains independent of shutdown internals.
 */
class IEBFShutdownIFace {
public:
    explicit IEBFShutdownIFace(IFrameworkInternal& aEBF) : mEBF(aEBF) {}
    virtual ~IEBFShutdownIFace() = default;

    virtual EEBFResult Shutdown(uint32_t aPolicy) = 0;
    virtual EEBFShutdownState ShutdownState() const = 0;
    virtual uint32_t ShutdownPolicy() const = 0;

protected:
    IFrameworkInternal& mEBF;
};


} // namespace ebf

#endif /* IEBFSHUTDOWNIFACE_HPP_ */
