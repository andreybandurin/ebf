#include "CEBFTimer.hpp"

namespace ebf {


using namespace std;

void CEBFTimer::Complete() {
    if (mRepeat > 0) {
        --mRepeat;
        mEndTime =
            chrono::steady_clock::now() + chrono::milliseconds(mTimeoutMs);
    } else if (EBF_TIMER_REPEAT_INFINITY == mRepeat) {
        mEndTime =
            chrono::steady_clock::now() + chrono::milliseconds(mTimeoutMs);
    }
}


} // namespace ebf
