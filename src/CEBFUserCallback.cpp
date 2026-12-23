/*****************************************************************************
 * CEBFUserCallback.cpp - RAII/TLS tracking for user callback execution
 *****************************************************************************/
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
