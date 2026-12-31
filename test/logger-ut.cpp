/*
 * CEBFLoggerTest.cpp - Unit tests for CEBFLogger
 * Copyright (C) 2026 Andrey Bandurin
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "CEBFLogger.hpp"

namespace {

using ::testing::_;
using ::testing::AnyNumber;
using ::testing::StrictMock;

using namespace std;
using namespace ebf;

class MockLogChannel : public IEBFLogChannel {
public:
    MockLogChannel()
        : IEBFLogChannel(
              static_cast<EEBFLogChannel>(EEEBFLogChannelCustomOffset + 1)) {}

    MOCK_METHOD(EEBFResult, Out, (const char* aMessage), (override));
};

class CEBFLoggerTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Keep the logger's own diagnostic messages out of the test channel.
        ASSERT_EQ(EEBFResOk, mLogger.SetComponentSeverity(EBF_COMPONENT_NAME,
                                                          EEBFLogSeverityMax));

        mChannel.reset(new StrictMock<MockLogChannel>());

        ON_CALL(*mChannel, Out(_)).WillByDefault(([this](const char* aMessage) {
            mMessages.push_back(aMessage ? aMessage : "");
            return EEBFResOk;
        }));
        EXPECT_CALL(*mChannel, Out(_)).Times(AnyNumber());

        ASSERT_EQ(EEBFResOk, mLogger.AddLogChannel(mChannel));
    }

    CEBFLogger mLogger;
    shared_ptr<StrictMock<MockLogChannel>> mChannel;
    vector<string> mMessages;
};

TEST_F(CEBFLoggerTest, FormattedApiWritesMessage) {
    EXPECT_EQ(EEBFResOk, mLogger.LogInfo("Unit", "value=%d", 42));

    ASSERT_EQ(1u, mMessages.size());
    EXPECT_NE(string::npos, mMessages[0].find("[I]"));
    EXPECT_NE(string::npos, mMessages[0].find("Unit"));
    EXPECT_NE(string::npos, mMessages[0].find("value=42"));
    EXPECT_EQ('\n', mMessages[0].back());
}

TEST_F(CEBFLoggerTest, DefaultSeverityFiltersLessSevereMessages) {
    EXPECT_EQ(EEBFResOk, mLogger.LogDebug("Unit", "hidden"));
    EXPECT_TRUE(mMessages.empty());

    EXPECT_EQ(EEBFResOk, mLogger.LogWarning("Unit", "visible"));
    ASSERT_EQ(1u, mMessages.size());
    EXPECT_NE(string::npos, mMessages[0].find("visible"));
}

TEST_F(CEBFLoggerTest, ComponentSeverityOverridesDefaultSeverity) {
    ASSERT_EQ(EEBFResOk,
              mLogger.SetComponentSeverity("Verbose", EEBFLogSeverityTrace));

    EXPECT_EQ(EEBFResOk, mLogger.LogTrace("Verbose", "trace message"));
    ASSERT_EQ(1u, mMessages.size());
    EXPECT_NE(string::npos, mMessages[0].find("trace message"));
}

TEST_F(CEBFLoggerTest, StreamWritesWhenNewlineIsInserted) {
    mLogger.Info("Unit") << "stream message" << endl;

    ASSERT_EQ(1u, mMessages.size());
    EXPECT_NE(string::npos, mMessages[0].find("[I]"));
    EXPECT_NE(string::npos, mMessages[0].find("stream message"));
    EXPECT_EQ('\n', mMessages[0].back());
}

TEST_F(CEBFLoggerTest, StreamFlushWritesUnterminatedMessage) {
    ostream& stream = mLogger.Info("Unit");
    stream << "flushed message";
    EXPECT_TRUE(mMessages.empty());

    stream << flush;

    ASSERT_EQ(1u, mMessages.size());
    EXPECT_NE(string::npos, mMessages[0].find("flushed message"));
    EXPECT_EQ('\n', mMessages[0].back());
}

TEST_F(CEBFLoggerTest, ChangingSeverityFlushesPreviousPartialMessage) {
    mLogger.Info("Unit") << "first partial";
    mLogger.Warning("Unit") << "second message" << '\n';

    ASSERT_EQ(2u, mMessages.size());
    EXPECT_NE(string::npos, mMessages[0].find("[I]"));
    EXPECT_NE(string::npos, mMessages[0].find("first partial"));
    EXPECT_NE(string::npos, mMessages[1].find("[W]"));
    EXPECT_NE(string::npos, mMessages[1].find("second message"));
}

TEST_F(CEBFLoggerTest, FormattedApiReportsChannelWriteFailure) {
    ON_CALL(*mChannel, Out(_))
        .WillByDefault(::testing::Return(EEBFResIOError));

    EXPECT_EQ(EEBFResIOError, mLogger.LogInfo("Unit", "write failure"));
}

TEST_F(CEBFLoggerTest, StreamFlushReportsChannelWriteFailure) {
    ON_CALL(*mChannel, Out(_))
        .WillByDefault(::testing::Return(EEBFResIOError));

    ostream& stream = mLogger.Info("Unit");
    stream << "write failure" << flush;

    EXPECT_TRUE(stream.bad());
}

TEST_F(CEBFLoggerTest, ConcurrentThreadStreamsKeepMessagesIntact) {
    const int threadCount = 6;
    const int messagesPerThread = 20;
    vector<thread> workers;

    for (int threadIndex = 0; threadIndex < threadCount; ++threadIndex) {
        workers.emplace_back([this, threadIndex, messagesPerThread]() {
            for (int messageIndex = 0; messageIndex < messagesPerThread;
                 ++messageIndex) {
                mLogger.Info("Worker") << "worker-" << threadIndex
                                       << "-message-" << messageIndex << '\n';
            }
        });
    }

    for (auto& worker : workers) {
        worker.join();
    }

    ASSERT_EQ(static_cast<size_t>(threadCount * messagesPerThread),
              mMessages.size());

    for (int threadIndex = 0; threadIndex < threadCount; ++threadIndex) {
        for (int messageIndex = 0; messageIndex < messagesPerThread;
             ++messageIndex) {
            ostringstream expected;
            expected << "worker-" << threadIndex << "-message-" << messageIndex
                     << '\n';

            const auto count = count_if(
                mMessages.begin(), mMessages.end(),
                [&expected](const string& message) {
                    return message.find(expected.str()) != string::npos;
                });
            EXPECT_EQ(1, count)
                << "Missing or duplicated message: " << expected.str();
        }
    }
}

}  // namespace
