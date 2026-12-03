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

#include <string>
#include <cstddef>

#include "IEBFLogger.hpp"

class CEBFLogChannelUART : public IEBFLogChannel {
public:
    CEBFLogChannelUART();

        CEBFLogChannelUART(const CEBFLogChannelUART&) = delete;
        CEBFLogChannelUART& operator=(const CEBFLogChannelUART&) = delete;

        bool Open(const std::string& portName, uint32_t aBaudRate);
        bool Write(const std::string& data);
        void Close();

        bool isOpen() const;
        std::string getLastError() const;

    protected:
#ifdef __WIN32
        void* mHandle = nullptr;
#elif defined(__unix__) || defined(__APPLE__)
        int mFd = 0;
#else
#error "Unsupported operating system"
#endif
        bool mIsOpen;
};

#endif  // CEBFLOGCHANNELUART_HPP
