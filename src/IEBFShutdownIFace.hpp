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

#include "IEBFFrameworkInternal.hpp"

namespace ebf {

/*
 * Shutdown control exposed between internal framework components.
 * The public IEBFramework API remains independent of shutdown internals.
 */
class IEBFShutdownIFace {
public:
    virtual ~IEBFShutdownIFace() = default;

    virtual EEBFResult RegisterShutdownThread(NativeThreadHandle& aThread) {
        return EBF().RegisterShutdownThread(aThread);
    }
    virtual void UnregisterShutdownThread(NativeThreadHandle aThread) {
        EBF().UnregisterShutdownThread(aThread);
    }
    virtual bool IsCurrentThreadRegistered() const {
        return EBF().IsCurrentThreadRegistered();
    }

    virtual EEBFResult Shutdown(uint32_t aPolicy) {
        return EBF().Shutdown(aPolicy);
    }
    virtual EEBFShutdownState ShutdownState() const {
        return EBF().ShutdownState();
    }
    virtual uint32_t ShutdownPolicy() const { return EBF().ShutdownPolicy(); }

protected:
    virtual IEBFFrameworkInternal& EBF() const = 0;
};

}  // namespace ebf

#endif /* IEBFSHUTDOWNIFACE_HPP_ */
