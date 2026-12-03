/*****************************************************************************
 * CEBFLogChannelUART.cpp - UART EBF log channel implementation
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

#include "CEBFLogChannelUART.hpp"

#include <cstring>
#include <cerrno>

#ifdef __WIN32
#include <windows.h>
#elif defined(__unix__) || defined(__APPLE__)
#include <unistd.h>
#include <fcntl.h>
#include <termios.h>
#include <sys/types.h>
#include <sys/stat.h>
#endif

CEBFLogChannelUART::CEBFLogChannelUART()
    : mIsOpen(false)
#ifdef __WIN32
      , handle_(INVALID_HANDLE_VALUE)
#elif defined(__unix__) || defined(__APPLE__)
      , mFd(-1)
#endif
{
}

CEBFLogChannelUART::~CEBFLogChannelUART()
{
    close();
}

bool CEBFLogChannelUART::setError(const std::string& error)
{
    lastError_ = error;
    return false;
}

bool CEBFLogChannelUART::open(const std::string& portName,
                unsigned int baudRate)
{
    close();
    lastError_.clear();

#ifdef __WIN32

    // Для COM10 и выше необходим формат \\.\COM10.
    std::string deviceName = portName;

    if (deviceName.find("COM") == 0 &&
        deviceName.size() > 4)
    {
        deviceName = "\\\\.\\" + deviceName;
    }

    HANDLE h = CreateFileA(
        deviceName.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        0,
        NULL
        );

    if (h == INVALID_HANDLE_VALUE)
    {
        return setError("CreateFile failed: " +
                        std::to_string(GetLastError()));
    }

    handle_ = h;

    DCB dcb;
    std::memset(&dcb, 0, sizeof(dcb));
    dcb.DCBlength = sizeof(dcb);

    if (!GetCommState(h, &dcb))
    {
        DWORD error = GetLastError();
        close();
        return setError("GetCommState failed: " +
                        std::to_string(error));
    }

    dcb.BaudRate = baudRate;
    dcb.ByteSize = 8;
    dcb.Parity   = NOPARITY;
    dcb.StopBits = ONESTOPBIT;

    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;

    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_DISABLE;
    dcb.fRtsControl = RTS_CONTROL_DISABLE;

    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;

    if (!SetCommState(h, &dcb))
    {
        DWORD error = GetLastError();
        close();
        return setError("SetCommState failed: " +
                        std::to_string(error));
    }

    COMMTIMEOUTS timeouts;
    std::memset(&timeouts, 0, sizeof(timeouts));

    // Запись будет ждать завершения передачи.
    timeouts.WriteTotalTimeoutConstant = 5000;

    if (!SetCommTimeouts(h, &timeouts))
    {
        DWORD error = GetLastError();
        close();
        return setError("SetCommTimeouts failed: " +
                        std::to_string(error));
    }

    // Очистка входного и выходного буферов.
    PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);

    isOpen_ = true;
    return true;

#elif defined(__unix__) || defined(__APPLE__)

    mFd = ::open(portName.c_str(), O_RDWR | O_NOCTTY | O_SYNC);

    if (mFd < 0)
    {
        return setError("open failed: " +
                        std::string(std::strerror(errno)));
    }

    struct termios tty;

    if (tcgetattr(mFd, &tty) != 0)
    {
        int error = errno;
        close();
        return setError("tcgetattr failed: " +
                        std::string(std::strerror(error)));
    }

    speed_t speed;

    switch (baudRate)
    {
        case 9600:   speed = B9600;   break;
        case 19200:  speed = B19200;  break;
        case 38400:  speed = B38400;  break;
        case 57600:  speed = B57600;  break;
        case 115200: speed = B115200; break;
#ifdef B230400
        case 230400: speed = B230400; break;
#endif
        default:
            close();
            return setError("Unsupported baud rate");
    }

    cfsetispeed(&tty, speed);
    cfsetospeed(&tty, speed);

    // 8N1.
    tty.c_cflag &= ~CSIZE;
    tty.c_cflag |= CS8;
    tty.c_cflag &= ~PARENB;
    tty.c_cflag &= ~CSTOPB;
    tty.c_cflag &= ~CRTSCTS;

    tty.c_cflag |= CLOCAL | CREAD;

    // Отключаем программное управление потоком.
    tty.c_iflag &= ~(IXON | IXOFF | IXANY);

    // Работаем в raw mode.
    tty.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
    tty.c_oflag &= ~OPOST;

    // Таймауты чтения (чтение в данном классе не реализовано).
    tty.c_cc[VMIN]  = 0;
    tty.c_cc[VTIME] = 0;

    if (tcsetattr(mFd, TCSANOW, &tty) != 0)
    {
        int error = errno;
        close();
        return setError("tcsetattr failed: " +
                        std::string(std::strerror(error)));
    }

    // Сброс буферов.
    tcflush(mFd, TCIOFLUSH);

    mIsOpen = true;
    return true;

#endif
}

bool CEBFLogChannelUART::write(const std::string& data)
{
    if (!mIsOpen)
    {
        return setError("UART port is not open");
    }

    const char* buffer = data.data();
    std::size_t remaining = data.size();

#ifdef __WIN32

    HANDLE h = static_cast<HANDLE>(handle_);

    while (remaining > 0)
    {
        DWORD written = 0;

        DWORD chunk = static_cast<DWORD>(
            remaining > 0x7FFFFFFF
                ? 0x7FFFFFFF
                : remaining
            );

        if (!WriteFile(h, buffer, chunk, &written, NULL))
        {
            return setError("WriteFile failed: " +
                            std::to_string(GetLastError()));
        }

        if (written == 0)
        {
            return setError("WriteFile: no data written");
        }

        buffer += written;
        remaining -= written;
    }

    return true;

#elif defined(__unix__) || defined(__APPLE__)

    while (remaining > 0)
    {
        ssize_t written = ::write(mFd, buffer, remaining);

        if (written < 0)
        {
            if (errno == EINTR)
                continue;

            return setError("write failed: " +
                            std::string(std::strerror(errno)));
        }

        if (written == 0)
        {
            return setError("write: no data written");
        }

        buffer += written;
        remaining -= static_cast<std::size_t>(written);
    }

    return true;

#endif
}

void CEBFLogChannelUART::close()
{
#ifdef __WIN32

    if (handle_ != INVALID_HANDLE_VALUE)
    {
        CloseHandle(static_cast<HANDLE>(handle_));
        handle_ = INVALID_HANDLE_VALUE;
    }

#elif defined(__unix__) || defined(__APPLE__)

    if (mFd >= 0)
    {
        ::close(mFd);
        mFd = -1;
    }

#endif

    mIsOpen = false;
}

bool CEBFLogChannelUART::isOpen() const
{
    return mIsOpen;
}

std::string CEBFLogChannelUART::getLastError() const
{
    return lastError_;
}
