#include "IEBFramework.hpp"

#include "itest.hpp"

int main() {
    auto ebf = IEBFramework::Create(100, 100, EEBFLogSeverityDebug);
    MyConsumer consumer1(*ebf, "Temp timer #1");
    MyConsumer consumer2(*ebf, "Temp timer #2");
    MyConsumer consumer3(*ebf, "Temp timer #3");

    ebf->SubscribeConsumer(&consumer1);
    ebf->StartTimer("Temp timer #1", 10, 3);
    //        ebf->StartTimer("Temp timer #2", 5, 1);

    for (auto i = 0; i < 10; ++i) {
        ebf->Run();
    }
    ebf->UnsubscribeConsumer(&consumer1);
    ebf->UnsubscribeConsumer(&consumer2);
    ebf->UnsubscribeConsumer(&consumer3);

    return 0;
}
