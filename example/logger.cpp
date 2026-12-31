#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"

#include <iostream>
#include <memory>

using namespace ebf;
using namespace std;

int main() {
    int result = 0;

    // Create the framework first: its Logger() service owns the logging setup
    // and is used by both the printf-style macros and the stream-style API.
    shared_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        cerr << "Cannot create EBF!" << endl;
        result = 1;
    } else {
        // Select the destinations for log records. The same record is sent
        // to every registered channel.
        EEBFResult consoleResult =
            ebf->Logger().AddLogChannel(EEBFLogChannelConsole);
        EEBFResult fileResult =
            ebf->Logger().AddLogChannel(EEBFLogChannelFile, "application.log");

        // A component has its own severity threshold. Messages below this
        // level are filtered out before they reach the output channels.
        EEBFResult severityResult =
            ebf->Logger().SetComponentSeverity(EXM_PROJECT_NAME,
                                               EEBFLogSeverityInfo);

        if (consoleResult != EEBFResOk || fileResult != EEBFResOk ||
            severityResult != EEBFResOk) {
            cerr << "Cannot configure EBF logger!" << endl;
            result = 1;
        } else {
            // printf-style logging is convenient when a message contains
            // values that need formatting.
            LOG_INFO(*ebf, EXM_PROJECT_NAME,
                     "Application %s started (instance %d)",
                     EXM_PROJECT_NAME, 1);

            // Use the _NA macro for a plain message without format arguments.
            LOG_WARNING_NA(*ebf, EXM_PROJECT_NAME,
                           "Configuration file was not found; defaults are used");

            // Stream-style logging is an equivalent alternative to the
            // printf-style API. Choose the style used by your project.
            ebf->Logger().Info(EXM_PROJECT_NAME)
                << "Application is ready" << endl;

            // Report an error with formatted context when an operation fails.
            LOG_ERROR(*ebf, EXM_PROJECT_NAME,
                      "Example operation failed with code %d", -1);
        }
        // Shutdown is the final step of the normal framework lifecycle.
        ebf->Shutdown();
    }

    return result;
}
