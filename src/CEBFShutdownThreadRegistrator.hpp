/******************************************************************************
 * CEBFShutdownThreadRegistrator.hpp - Scoped shutdown thread registration
 * declaration Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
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
 ******************************************************************************/

#ifndef CEBFSHUTDOWNTHREADREGISTRATOR_H
#define CEBFSHUTDOWNTHREADREGISTRATOR_H

#include "EBFGeneral.hpp"
#include "CEBFPlatformDependent.hpp"

namespace ebf {

class IEBFrameworkInternal;

/*
 * Registers the current thread for the lifetime of a Run() call or an
 * AsyncTask worker loop. The coordinator uses this registry only to decide
 * whether Shutdown() must return Pending instead of waiting on itself.
 */
class CEBFShutdownThreadRegistrator {
public:
    explicit CEBFShutdownThreadRegistrator(IEBFrameworkInternal& aEBF);
    ~CEBFShutdownThreadRegistrator();

    CEBFShutdownThreadRegistrator(const CEBFShutdownThreadRegistrator&) =
        delete;
    CEBFShutdownThreadRegistrator& operator=(
        const CEBFShutdownThreadRegistrator&) = delete;

    EEBFResult Result() const { return mResult; }

private:
    IEBFrameworkInternal& mEBF;
    NativeThreadHandle mThread;
    EEBFResult mResult;
};

}  // namespace ebf

#endif /* CEBFSHUTDOWNTHREADREGISTRATOR_H */
