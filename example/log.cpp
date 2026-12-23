#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"

using namespace ebf;

using namespace std;

static const char* longStr =
    "******************************\n"
    "*************** **************\n"
    "*********  ***** *************\n"
    "*********  ****** ************\n"
    "****************** ***********\n"
    "****************** ***********\n"
    "*********  ****** ************\n"
    "*********  ***** *************\n"
    "*************** **************\n"
    "******************************";

int main() {
    {
        shared_ptr<IEBFramework> ebf(IEBFramework::Create());

        if (!ebf) {
            cout << "Cannot create EBF!" << endl;
        } else {
            // Changel severity from default (Info) to Trace for this app
            ebf->Logger().SetComponentSeverity(EXM_PROJECT_NAME,
                                               EEBFLogSeverityTrace);
            // Log to console, file and CSV file
            ebf->Logger().AddLogChannel(EEBFLogChannelConsole);
            ebf->Logger().AddLogChannel(EEBFLogChannelFile, "log.txt");
            ebf->Logger().AddLogChannel(EEBFLogChannelCSVFile, "log.csv", ';');

            // Trace function name only
            TRACE_FUNC(*ebf, EXM_PROJECT_NAME);
            // Trace info (no arguments)
            LOG_TRACE_NA(*ebf, EXM_PROJECT_NAME, "Simple trace");
            // Trace info
            LOG_TRACE(*ebf, EXM_PROJECT_NAME, "Complex debug: %s, %d, %f",
                      "string", 1, 2.3);
            // Trace info (stream-style)
            ebf->Logger().Trace(EXM_PROJECT_NAME)
                << "Stream: string, " << 1 << ", " << 2.3 << endl;

            // The same for Debug, Info, Warning, Panic
            LOG_DEBUG_NA(*ebf, EXM_PROJECT_NAME, "Simple debug");
            LOG_DEBUG(*ebf, EXM_PROJECT_NAME, "Complex debug: %s, %d, %f",
                      "string", 1, 2.3);
            ebf->Logger().Debug(EXM_PROJECT_NAME)
                << "Stream: string, " << 1 << ", " << 2.3 << endl;

            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Simple info");
            LOG_INFO(*ebf, EXM_PROJECT_NAME, "Complex info: %s, %d, %f",
                     "string", 1, 2.3);
            ebf->Logger().Info(EXM_PROJECT_NAME)
                << "Stream: string, " << 1 << ", " << 2.3 << endl;

            LOG_WARNING_NA(*ebf, EXM_PROJECT_NAME, "Simple warning");
            LOG_WARNING(*ebf, EXM_PROJECT_NAME, "Complex warning: %s, %d, %f",
                        "string", 1, 2.3);
            ebf->Logger().Warning(EXM_PROJECT_NAME)
                << "Stream: string, " << 1 << ", " << 2.3 << endl;

            LOG_ERROR_NA(*ebf, EXM_PROJECT_NAME, "Simple error");
            LOG_ERROR(*ebf, EXM_PROJECT_NAME, "Complex error: %s, %d, %f",
                      "string", 1, 2.3);
            ebf->Logger().Error(EXM_PROJECT_NAME)
                << "Stream: string, " << 1 << ", " << 2.3 << endl;

            LOG_PANIC_NA(*ebf, EXM_PROJECT_NAME, "Simple panic");
            LOG_PANIC(*ebf, EXM_PROJECT_NAME, "Complex panic: %s, %d, %f",
                      "string", 1, 2.3);
            ebf->Logger().Panic(EXM_PROJECT_NAME)
                << "Stream: string, " << 1 << ", " << 2.3 << endl;

            // Log rough data by using pritf-style and stream interface
            ebf->Logger().Log((string(longStr) + "\n").c_str());
            ebf->Logger() << longStr << endl;

            LOG_INFO((*ebf), EXM_PROJECT_NAME, "Close %s app...",
                     EXM_PROJECT_NAME);
        }
    }

    return 0;
}
