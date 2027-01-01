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

#include <cstring>

#include "CEBFPlatformDependent.hpp"

#include "CEBFLogChannel.hpp"
#include "CEBFLogger.hpp"

namespace ebf {

using namespace std;

// Avoid recurse block of CEBFChannelBuffer::mMtx
#ifdef TRACE_FUNC
#undef TRACE_FUNC
#undef EBF_TRACE_FUNC
#undef LOG_TRACE
#undef EBF_LOG_TRACE
#undef LOG_DEBUG
#undef EBF_LOG_DEBUG
#undef LOG_INFO
#undef EBF_LOG_INFO
#undef LOG_WARNING
#undef EBF_LOG_WARNING
#undef LOG_ERROR
#undef EBF_LOG_ERROR
#undef LOG_PANIC
#undef EBF_LOG_PANIC
#endif

EEBFResult CEBFLogChannelFile::Init() {
    EEBFResult ret = EEBFResOk;

    if (!mFile->is_open()) {
        mFile->open(mFileName, fstream::out | fstream::app);
        ret = (ios_base::goodbit == mFile->rdstate()) ? EEBFResOk
                                                      : EEBFResIOError;
        mReady = EEBFResOk == ret;
    }

    return ret;
}

EEBFResult CEBFLogChannelFile::Out(char const* aStr) {
    EEBFResult ret = EEBFResIOError;

    if (mFile->is_open()) {
        *mFile << aStr;
        mFile->flush();

        /* A successful open does not guarantee that the write or flush
         * completed (for example, the disk may become full). */
        if (mFile->good()) {
            ret = EEBFResOk;
        }
    }

    return ret;
}

EEBFResult CEBFLogChannelCSVFile::Out(char const* aStr) {
    string str(aStr);
    const size_t len = str.length();
    size_t offset = 0;
    list<size_t> fields{DATA_LEN, TIME_LEN + 1 + MS_LEN, SEVERITY_LEN,
                        COMPONENT_LEN};

    for (const auto& l : fields) {
        offset += l;
        if (offset >= len) {
            break;
        }
        str[offset++] = mSeparator;
    }

    return CEBFLogChannelFile::Out(str.c_str());
}

EEBFResult CEBFLogChannelUART::Init() {
    EEBFResult ret = EEBFResOk;
    if (!mReady) {
        ret = CEBFPlatformDependent::OpenSerialPort(mPortName, mBaudRate,
                                                    mHandle, mFd);
        mReady = (ret == EEBFResOk);
    }
    return ret;
}

EEBFResult CEBFLogChannelUART::Out(const char* aStr) {
    EEBFResult ret = EEBFResOk;
    if (mReady) {
        ret = CEBFPlatformDependent::WriteSerialPort(mHandle, mFd, aStr,
                                                     strlen(aStr));
    }
    return ret;
}

void CEBFLogChannelUART::close() {
    CEBFPlatformDependent::CloseSerialPort(mHandle, mFd);
    mReady = false;
}

}  // namespace ebf
