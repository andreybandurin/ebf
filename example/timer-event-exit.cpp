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

using namespace ebf;
// clang-format on
#endif

using namespace std;

int main() {
    {
#if defined(_WIN32) || defined(_WIN64)
        timeBeginPeriod(1);
#endif

        shared_ptr<IEBFramework> ebf(
            IEBFramework::Create(1000, 1050, EEBFLogSeverityInfo));

        this_thread::sleep_for(chrono::milliseconds(100));

        if (!ebf) {
            cout << "Cannot create EBF!" << endl;
        } else {
            LOG_INFO_NA((*ebf), "Example", "Start example app...");

            CTimerConsumer consumer1(*ebf, "T1");
            CTimerConsumer consumer2(*ebf, "T2");
            CTimerConsumer consumer3(*ebf, "T3");

            ebf->StartTimer("T1", 200, 2);
            ebf->StartTimer("T2", 70, 1);
            ebf->StartTimer("T3", 100, 4);
            ebf->StartTimer("T4", 30, 1);

            thread thread([&ebf]() {
                this_thread::sleep_for(chrono::milliseconds(320));
                LOG_INFO_NA((*ebf), "Example", "Exiting EBF...");
                ebf->Exit();
            });

            for (auto i = 0; i < 4; ++i) {
                LOG_TRACE((*ebf), "Example", "Step: %d", i);
                ebf->Run();
            }

            thread.join();
            LOG_INFO_NA((*ebf), "Example", "Example app finished");
        }
    }

    this_thread::sleep_for(chrono::milliseconds(100));

#if defined(_WIN32) || defined(_WIN64)
    timeEndPeriod(1);
#endif

    return 0;
}
