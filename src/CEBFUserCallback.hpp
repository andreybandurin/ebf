/*****************************************************************************
 * CEBFUserCallback.hpp - RAII guard for user callback execution
 *****************************************************************************/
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
