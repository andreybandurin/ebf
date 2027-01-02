/******************************************************************************
 * CEBFShutdownThreadRegistrator.hpp - Scoped shutdown thread registration
 * implementation Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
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

#include "CEBFShutdownThreadRegistrator.hpp"
#include "IEBFramework.hpp"
#include "IEBFrameworkInternal.hpp"

namespace ebf {

CEBFShutdownThreadRegistrator::CEBFShutdownThreadRegistrator(
    IEBFrameworkInternal& aEBF)
    : mEBF(aEBF)
    , mThread(CEBFPlatformDependent::GetCurrentNativeThreadHandle())
    , mResult(mEBF.RegisterShutdownThread(mThread)) {}

CEBFShutdownThreadRegistrator::~CEBFShutdownThreadRegistrator() {
    if (mResult == EEBFResOk) {
        mEBF.UnregisterShutdownThread(mThread);
    } else {
        CEBFPlatformDependent::CloseNativeThreadHandle(mThread);
    }
}

}  // namespace ebf
