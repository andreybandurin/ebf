/******************************************************************************
 * CEBFUserCallback.cpp - RAII and TLS tracking for user callback execution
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

#include "CEBFUserCallback.hpp"
#include <algorithm>
#include <vector>

namespace ebf {

static std::vector<const IEBFFrameworkInternal*>& callbackStack() {
    static thread_local std::vector<const IEBFFrameworkInternal*> stack;

    return stack;
}
CEBFUserCallbackGuard::CEBFUserCallbackGuard(IEBFFrameworkInternal& aEBF)
    : mEBF(aEBF) {
    callbackStack().push_back(&mEBF);
    mEBF.EnterUserCallback();
}
CEBFUserCallbackGuard::~CEBFUserCallbackGuard() {
    std::vector<const IEBFFrameworkInternal*>& stack = callbackStack();

    if (!stack.empty() && stack.back() == &mEBF) {
        stack.pop_back();
    } else {
        std::vector<const IEBFFrameworkInternal*>::reverse_iterator it =
            std::find(stack.rbegin(), stack.rend(), &mEBF);

        if (it != stack.rend()) {
            stack.erase((it + 1).base());
        }
    }

    mEBF.LeaveUserCallback();
}
bool CEBFUserCallbackGuard::IsActive(const IEBFFrameworkInternal& aEBF) {
    const std::vector<const IEBFFrameworkInternal*>& stack = callbackStack();

    return std::find(stack.begin(), stack.end(), &aEBF) != stack.end();
}
}  // namespace ebf
