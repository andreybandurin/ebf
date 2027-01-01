/*
 * event.cpp - Basic event delivery example
 * Copyright (C) 2026 Andrey Bandurin <Andrey.Bandurin@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://gnu.org>.
 */

#include <memory>
#include <string>
#include <thread>

#include "IEBFLogger.hpp"
#include "IEBFramework.hpp"
#include "TEBFEvent.hpp"

using namespace ebf;
using namespace std;

// Application data carried by the event. The event owns a copy of this value.
struct OrderData {
    uint32_t mOrderId;
    string mStatus;
};

// Declare the event type and its matching consumer interface.
EBF_DECLARE_DATA_EVENT(COrderUpdatedEvent, IOrderUpdatedEventConsumer, OrderData)

// A component interested in order updates subscribes during construction
// and unsubscribes before it is destroyed.
class COrderUpdatedConsumer : public IOrderUpdatedEventConsumer {
public:
    explicit COrderUpdatedConsumer(IEBFramework& aEBF) : mEBF(aEBF) {
        mEBF.SubscribeConsumer(this);
    }

    virtual ~COrderUpdatedConsumer() {
        mEBF.UnsubscribeConsumer(this);
    }

    void HandleEvent(const COrderUpdatedEvent& aEvent) override {
        const OrderData& data = aEvent.Data();
        LOG_INFO(mEBF, EXM_PROJECT_NAME,
                 "Order %u status changed to '%s'",
                 data.mOrderId, data.mStatus.c_str());
    }

private:
    IEBFramework& mEBF;
};

int main() {
    int result = 0;
    unique_ptr<IEBFramework> ebf(IEBFramework::Create());

    if (!ebf) {
        result = 1;
    } else {
        ebf->Logger().AddLogChannel(EEBFLogChannelConsole);
        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                    "Start order notification example");

        {
            // The consumer must outlive the Run thread because it remains
            // subscribed while events are being dispatched.
            COrderUpdatedConsumer consumer(*ebf);

            // Run() with default arguments is the normal application event
            // loop. It blocks, so it runs on a dedicated thread while the
            // main thread performs application work and eventually calls Exit().
            thread runThread([&ebf]() {
                LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Start event processing");
                ebf->Run();
                LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Event processing stopped");
            });

            // SendEvent copies the event into the framework queue. The Run
            // thread later dispatches it and calls HandleEvent() on consumer.
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Send order update");
            ebf->SendEvent(COrderUpdatedEvent({42, "shipped"}));

            // Exit queues its service event after pending work, so the order
            // update is dispatched before Run() returns.
            LOG_INFO_NA(*ebf, EXM_PROJECT_NAME, "Request event loop exit");
            ebf->Exit();
            runThread.join();
        }

        // Destroy the consumer before shutting down its framework.
        // Shutdown is the standard lifecycle step before EBF destruction.
        ebf->Shutdown();
        LOG_INFO_NA(*ebf, EXM_PROJECT_NAME,
                    "Order notification example completed");
    }

    return result;
}
