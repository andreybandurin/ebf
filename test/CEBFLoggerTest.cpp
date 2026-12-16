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
using ::testing::Invoke;
using ::testing::StrictMock;

class MockLogChannel : public IEBFLogChannel {
public:
    MockLogChannel() : IEBFLogChannel(EEEBFLogChannelCustomOffset) {}

    MOCK_METHOD(EEBFResult, Out, (const char* aMessage), (override));
};

class CEBFLoggerTest : public ::testing::Test {
protected:
    void SetUp() override {
        // Keep the logger's own diagnostic messages out of the test channel.
        ASSERT_EQ(EEBFResOk,
                  logger_.SetComponentSeverity(EBF_COMPONENT,
                                                EEBFLogSeverityMax));

        channel_.reset(new StrictMock<MockLogChannel>());

        ON_CALL(*channel_, Out(_))
            .WillByDefault(Invoke([this](const char* aMessage) {
                messages_.push_back(aMessage ? aMessage : "");
                return EEBFResOk;
            }));
        EXPECT_CALL(*channel_, Out(_)).Times(AnyNumber());

        ASSERT_EQ(EEBFResOk, logger_.AddLogChannel(channel_));
    }

    CEBFLogger logger_;
    std::shared_ptr<StrictMock<MockLogChannel>> channel_;
    std::vector<std::string> messages_;
};

TEST_F(CEBFLoggerTest, FormattedApiWritesMessage) {
    EXPECT_EQ(EEBFResOk, logger_.LogInfo("Unit", "value=%d", 42));

    ASSERT_EQ(1u, messages_.size());
    EXPECT_NE(std::string::npos, messages_[0].find("[I]"));
    EXPECT_NE(std::string::npos, messages_[0].find("Unit"));
    EXPECT_NE(std::string::npos, messages_[0].find("value=42"));
    EXPECT_EQ('\n', messages_[0].back());
}

TEST_F(CEBFLoggerTest, DefaultSeverityFiltersLessSevereMessages) {
    EXPECT_EQ(EEBFResOk, logger_.LogDebug("Unit", "hidden"));
    EXPECT_TRUE(messages_.empty());

    EXPECT_EQ(EEBFResOk, logger_.LogWarning("Unit", "visible"));
    ASSERT_EQ(1u, messages_.size());
    EXPECT_NE(std::string::npos, messages_[0].find("visible"));
}

TEST_F(CEBFLoggerTest, ComponentSeverityOverridesDefaultSeverity) {
    ASSERT_EQ(EEBFResOk,
              logger_.SetComponentSeverity("Verbose",
                                           EEBFLogSeverityTrace));

    EXPECT_EQ(EEBFResOk, logger_.LogTrace("Verbose", "trace message"));
    ASSERT_EQ(1u, messages_.size());
    EXPECT_NE(std::string::npos, messages_[0].find("trace message"));
}

TEST_F(CEBFLoggerTest, StreamWritesWhenNewlineIsInserted) {
    logger_.Info("Unit") << "stream message" << std::endl;

    ASSERT_EQ(1u, messages_.size());
    EXPECT_NE(std::string::npos, messages_[0].find("[I]"));
    EXPECT_NE(std::string::npos, messages_[0].find("stream message"));
    EXPECT_EQ('\n', messages_[0].back());
}

TEST_F(CEBFLoggerTest, StreamFlushWritesUnterminatedMessage) {
    std::ostream& stream = logger_.Info("Unit");
    stream << "flushed message";
    EXPECT_TRUE(messages_.empty());

    stream << std::flush;

    ASSERT_EQ(1u, messages_.size());
    EXPECT_NE(std::string::npos, messages_[0].find("flushed message"));
    EXPECT_EQ('\n', messages_[0].back());
}

TEST_F(CEBFLoggerTest, ChangingSeverityFlushesPreviousPartialMessage) {
    logger_.Info("Unit") << "first partial";
    logger_.Warning("Unit") << "second message" << '\n';

    ASSERT_EQ(2u, messages_.size());
    EXPECT_NE(std::string::npos, messages_[0].find("[I]"));
    EXPECT_NE(std::string::npos, messages_[0].find("first partial"));
    EXPECT_NE(std::string::npos, messages_[1].find("[W]"));
    EXPECT_NE(std::string::npos, messages_[1].find("second message"));
}

TEST_F(CEBFLoggerTest, ConcurrentThreadStreamsKeepMessagesIntact) {
    const int threadCount = 6;
    const int messagesPerThread = 20;
    std::vector<std::thread> workers;

    for (int threadIndex = 0; threadIndex < threadCount; ++threadIndex) {
        workers.emplace_back([this, threadIndex, messagesPerThread]() {
            for (int messageIndex = 0; messageIndex < messagesPerThread;
                 ++messageIndex) {
                logger_.Info("Worker")
                    << "worker-" << threadIndex << "-message-" << messageIndex
                    << '\n';
            }
        });
    }

    for (auto& worker : workers) {
        worker.join();
    }

    ASSERT_EQ(static_cast<size_t>(threadCount * messagesPerThread),
              messages_.size());

    for (int threadIndex = 0; threadIndex < threadCount; ++threadIndex) {
        for (int messageIndex = 0; messageIndex < messagesPerThread;
             ++messageIndex) {
            std::ostringstream expected;
            expected << "worker-" << threadIndex << "-message-" << messageIndex;

            const auto count = std::count_if(
                messages_.begin(), messages_.end(),
                [&expected](const std::string& message) {
                    return message.find(expected.str()) != std::string::npos;
                });
            EXPECT_EQ(1, count) << "Missing or duplicated message: "
                                << expected.str();
        }
    }
}

}  // namespace
