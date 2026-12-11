/*****************************************************************************
 * CEBFLogChannelUART.hpp - UART EBF log channel class declaration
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
 *****************************************************************************/

#ifndef CEBFLOGCHANNELUART_HPP
#define CEBFLOGCHANNELUART_HPP

#include <cstddef>
#include <sstream>
#include <string>
#if defined(__WIN32) || defined(__WIN64)
#include <windows.h>
#endif

#include "IEBFLogger.hpp"

class CEBFLogChannelUART : public IEBFLogChannel {
public:
    CEBFLogChannelUART(const std::string& aPortName, uint32_t aBaudRate)
        : IEBFLogChannel(EEBFLogChannelUART)
        , mPortName(aPortName)
        , mBaudRate(aBaudRate)
        ,
#if defined(__WIN32) || defined(__WIN64)
        mHandle(INVALID_HANDLE_VALUE)
#elif defined(__unix__) || defined(__APPLE__)
        mFd(-1)
#endif
    {
    }
    virtual ~CEBFLogChannelUART() { close(); }

    EEBFResult Init() override;
    const std::string& PortName() const { return mPortName; }
    bool operator==(const IEBFLogChannel& aInstance) const override {
        bool ret = false;

        try {
            const auto& castedChannel =
                dynamic_cast<const CEBFLogChannelUART&>(aInstance);

            ret = IEBFLogChannel::operator==(aInstance) &&
                  mPortName == castedChannel.PortName();
        } catch (...) {}

        return ret;
    }
    bool operator==(const CEBFLogChannelUART& aInstance) const {
        return IEBFLogChannel::operator==(aInstance) &&
               mPortName == aInstance.mPortName;
    }

    std::ostream& LogStream() override {
        mSs.clear();
        return mSs;
    }
    EEBFResult Out(const char* aStr) override;

protected:
    void close();

protected:
    std::string mPortName;
    uint32_t mBaudRate = 0;
#ifdef __WIN32
    void* mHandle = nullptr;
#elif defined(__unix__) || defined(__APPLE__)
    int mFd = 0;
#else
#error "Unsupported operating system"
#endif
    std::stringstream mSs;
};

#endif  // CEBFLOGCHANNELUART_HPP
