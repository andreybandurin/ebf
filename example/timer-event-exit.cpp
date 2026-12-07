#include "IEBFramework.hpp"

int main() {
    auto ebf = IEBFramework::Create(100, 100, EEBFLogSeverityDebug);

    ebf->Run();

    return 0;
}
