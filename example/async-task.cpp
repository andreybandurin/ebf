#include <chrono>
#include <list>
#include <thread>

#include "IEBFAsyncTask.hpp"
#include "IEBFLogger.hpp"
#include "IEBFTimerEvent.hpp"
#include "IEBFramework.hpp"
#include "TEBFAsyncTaskEvent.hpp"

#if defined(_WIN32) || defined(_WIN64)
#pragma comment(lib, "winmm.lib")
// clang-format off
#include <windows.h>
#include <mmsystem.h>
// clang-format on
#endif

using namespace std;
using namespace chrono;

int main() {
    {
#if defined(_WIN32) || defined(_WIN64)
        timeBeginPeriod(1);
#endif
        shared_ptr<IEBFramework> ebf(IEBFramework::Create());

        if (!ebf) {
            cout << "Cannot create EBF!" << endl;
        } else {
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "TBD...");
        }
    }

#if defined(_WIN32) || defined(_WIN64)
    timeEndPeriod(1);
#endif

    return 0;
}
