/******************************************************************************
 * CEBFUserCallback.hpp - RAII guard for user callback execution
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

#ifndef CEBFUSERCALLBACK_HPP_
#define CEBFUSERCALLBACK_HPP_
#include "IEBFFrameworkInternal.hpp"

namespace ebf {

class CEBFUserCallbackGuard {
public:
    explicit CEBFUserCallbackGuard(IEBFFrameworkInternal& aEBF);
    ~CEBFUserCallbackGuard();

    CEBFUserCallbackGuard(const CEBFUserCallbackGuard&) = delete;
    CEBFUserCallbackGuard& operator=(const CEBFUserCallbackGuard&) = delete;

    static bool IsActive(const IEBFFrameworkInternal& aEBF);

private:
    IEBFFrameworkInternal& mEBF;
};

}  // namespace ebf

#endif /* CEBFUSERCALLBACK_HPP_ */
