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

#include <cerrno>
#include <cstring>

#if defined(__WIN32) || defined(__WIN64)
#include <windows.h>
#elif defined(__unix__) || defined(__APPLE__)
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <termios.h>
#include <unistd.h>
#endif

#include "CEBFLogChannelUART.hpp"
#include "CEBFLogger.hpp"

using namespace std;

EEBFResult CEBFLogChannelUART::Init() {
    EEBFResult ret = EEBFResOk;

    while (!mReady) {
        DCB dcb;
        string deviceName = mPortName;
        HANDLE h = INVALID_HANDLE_VALUE;

#ifdef __WIN32
        // For COM10 and higher the next format must be used:  \\.\COM10.
        if (deviceName.find("COM") == 0 && deviceName.size() > 4) {
            deviceName = "\\\\.\\" + deviceName;
        }

        h = CreateFileA(deviceName.c_str(), GENERIC_READ | GENERIC_WRITE, 0,
                        NULL, OPEN_EXISTING, 0, NULL);

        if (h == INVALID_HANDLE_VALUE) {
            EBF_LOG_ERROR("CreateFile failed: %s", to_string(GetLastError()));
            ret = EEBFResIOError;
            break;
        }

        mHandle = h;
        memset(&dcb, 0, sizeof(dcb));
        dcb.DCBlength = sizeof(dcb);

        if (!GetCommState(h, &dcb)) {
            EBF_LOG_ERROR("GetCommState failed: %s", to_string(GetLastError()));
            ret = EEBFResIOError;
            break;
        }

        dcb.BaudRate = mBaudRate;
        dcb.ByteSize = 8;
        dcb.Parity = NOPARITY;
        dcb.StopBits = ONESTOPBIT;

        dcb.fBinary = TRUE;
        dcb.fParity = FALSE;

        dcb.fOutxCtsFlow = FALSE;
        dcb.fOutxDsrFlow = FALSE;
        dcb.fDtrControl = DTR_CONTROL_DISABLE;
        dcb.fRtsControl = RTS_CONTROL_DISABLE;

        dcb.fOutX = FALSE;
        dcb.fInX = FALSE;

        if (!SetCommState(h, &dcb)) {
            EBF_LOG_ERROR("SetCommState failed: %s", to_string(GetLastError()));
            ret = EEBFResIOError;
            break;
        }

        COMMTIMEOUTS timeouts;
        memset(&timeouts, 0, sizeof(timeouts));

        // Wrinig will wait transfer complete
        timeouts.WriteTotalTimeoutConstant = 5000;

        if (!SetCommTimeouts(h, &timeouts)) {
            EBF_LOG_ERROR("SetCommTimeouts failed: %s",
                          to_string(GetLastError()));
            ret = EEBFResIOError;
            break;
        }
        PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
#elif defined(__unix__) || defined(__APPLE__)
        mFd = ::open(mPortName.c_str(), O_RDWR | O_NOCTTY | O_SYNC);

        if (mFd < 0) {
            EBF_LOG_ERROR("open failed: %s", to_string(GetLastError()));
            ret = EEBFResIOError;
            break;
        }

        struct termios tty;

        if (tcgetattr(mFd, &tty) != 0) {
            EBF_LOG_ERROR("tcgetattr failed: %s", strerror(errno));
            ret = EEBFResIOError;
            break;
        }

        speed_t speed;

        switch (mBaudRate) {
            case 9600:
                speed = B9600;
                break;
            case 19200:
                speed = B19200;
                break;
            case 38400:
                speed = B38400;
                break;
            case 57600:
                speed = B57600;
                break;
            case 115200:
                speed = B115200;
                break;
#ifdef B230400
            case 230400:
                speed = B230400;
                break;
#endif
            default:
                EBF_LOG_ERROR("Invalid baud rate: %u", mBaudRate);
                ret = EEBFResInvalidArgument;
                break;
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

        // Disable software flow control
        tty.c_iflag &= ~(IXON | IXOFF | IXANY);

        // Raw mode
        tty.c_lflag &= ~(ICANON | ECHO | ECHOE | ISIG);
        tty.c_oflag &= ~OPOST;

        // No read timeout needed
        tty.c_cc[VMIN] = 0;
        tty.c_cc[VTIME] = 0;

        if (tcsetattr(mFd, TCSANOW, &tty) != 0) {
            EBF_LOG_ERROR("tcsetattr failed: %s", strerror(errno));
            ret = EEBFResIOError;
            break;
        }
        tcflush(mFd, TCIOFLUSH);
#endif
        mRead = true;
        break;
    }

    if (ret != EEBFResOk) {
        mReady = false;
        close();
    }

    return ret;
}

EEBFResult CEBFLogChannelUART::out(const char* aStr) {
    EEBFResult ret = EEBFResOk;

    if (mReady) {
        size_t remaining = strlen(aStr);

#if defined(__WIN32) || defined(__WIN64)
        HANDLE h = static_cast<HANDLE>(mHandle);

        while (remaining > 0) {
            DWORD written = 0;

            DWORD chunk = static_cast<DWORD>(
                remaining > 0x7FFFFFFF ? 0x7FFFFFFF : remaining);

            if (!WriteFile(h, aStr, chunk, &written, NULL)) {
                EBF_LOG_ERROR("WriteFile failed: %s",
                              to_string(GetLastError()));
                ret = EEBFResIOError;
                break;
            }

            if (written == 0) {
                EBF_LOG_ERROR_NA("WriteFile: no data written");
                ret = EEBFResIOError;
                break;
            }

            buffer += written;
            remaining -= written;
        }

#elif defined(__unix__) || defined(__APPLE__)
        while (remaining > 0) {
            ssize_t written = ::write(mFd, buffer, remaining);

            if (written < 0) {
                if (errno == EINTR)
                    continue;

                EBF_LOG_ERROR("write failed: %s", strerror(errno));
                ret = EEBFResIOError;
                break;
            }

            if (written == 0) {
                EBF_LOG_ERROR_NA("No data written");
                ret = EEBFResIOError;
                break;
            }

            buffer += written;
            remaining -= static_cast<size_t>(written);
        }
#endif
    }

    return ret;
}

void CEBFLogChannelUART::close() {
#if defined(__WIN32) || defined(__WIN64)
    if (mHandle != INVALID_HANDLE_VALUE) {
        CloseHandle(static_cast<HANDLE>(mHandle));
        mHandle = INVALID_HANDLE_VALUE;
    }
#elif defined(__unix__) || defined(__APPLE__)
    if (mFd >= 0) {
        ::close(mFd);
        mFd = -1;
    }
#endif
    mReady = false;
}
