/******************************************************************************
 * CEBFShutdownThreadRegistration.hpp - Scoped shutdown thread registration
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
 ******************************************************************************/

#ifndef CEBFSHUTDOWNTHREADREGISTRATION_HPP_
#define CEBFSHUTDOWNTHREADREGISTRATION_HPP_

#include "IEBFFrameworkInternal.hpp"

namespace ebf {

/*
 * Registers the current thread for the lifetime of a Run() call or an
 * AsyncTask worker loop. The coordinator uses this registry only to decide
 * whether Shutdown() must return Pending instead of waiting on itself.
 */
class CEBFShutdownThreadRegistration {
public:
    explicit CEBFShutdownThreadRegistration(IEBFFrameworkInternal& aEBF)
        : mEBF(aEBF)
        , mThread()
        , mResult(mEBF.RegisterShutdownThread(mThread)) {}

    ~CEBFShutdownThreadRegistration() {
        if (mResult == EEBFResOk) {
            mEBF.UnregisterShutdownThread(mThread);
        }
    }

    CEBFShutdownThreadRegistration(const CEBFShutdownThreadRegistration&) =
        delete;
    CEBFShutdownThreadRegistration& operator=(
        const CEBFShutdownThreadRegistration&) = delete;

    EEBFResult Result() const { return mResult; }

private:
    IEBFFrameworkInternal& mEBF;
    NativeThreadHandle mThread;
    EEBFResult mResult;
};

}  // namespace ebf

#endif /* CEBFSHUTDOWNTHREADREGISTRATION_HPP_ */
