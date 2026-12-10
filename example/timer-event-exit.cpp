#include <chrono>
#include <thread>

#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"

#include "itest.hpp"

#if defined(_WIN32) || defined(_WIN64)
#pragma comment(lib, "winmm.lib")
// clang-format off
#include <windows.h>
#include <mmsystem.h>
// clang-format on
#endif

using namespace std;

int main() {
    {
#if defined(_WIN32) || defined(_WIN64)
        timeBeginPeriod(1);
#endif

        auto ebf = shared_ptr<IEBFramework>(
            IEBFramework::Create(1000, 1050, EEBFLogSeverityTrace));

        this_thread::sleep_for(chrono::milliseconds(100));

        if (!ebf) {
            cout << "Cannot create EBF!" << endl;
        } else {
            LOG_INFO_NA((*ebf), "Example", "Start example app...");

            MyConsumer consumer1(*ebf, "T1");
            MyConsumer consumer2(*ebf, "T2");
            MyConsumer consumer3(*ebf, "T3");

            ebf->StartTimer("T1", 100, 3);
            //        ebf->StartTimer("T2", 50, 1);

            for (auto i = 0; i < 3; ++i) {
                ebf->Run();
            }

            LOG_INFO_NA((*ebf), "Example", "Example app finished");
        }
    }

    this_thread::sleep_for(chrono::milliseconds(100));
#if defined(_WIN32) || defined(_WIN64)
    timeEndPeriod(1);
#endif

    return 0;
}
