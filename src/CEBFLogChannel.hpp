#ifndef CEBFLOGCHANNEL_HPP
#define CEBFLOGCHANNEL_HPP

#include <fstream>
#include <mutex>
#include <typeinfo>

#include "IEBFLogger.hpp"

namespace ebf {

class CEBFLogChannelDummy : public IEBFLogChannel {
public:
    CEBFLogChannelDummy() : IEBFLogChannel(EEBFLogChannelDummy) {}
    virtual ~CEBFLogChannelDummy() {}

    EEBFResult Out(const char*) override { return EEBFResOk; }
};

class CEBFLogChannelConsole : public IEBFLogChannel {
public:
    CEBFLogChannelConsole() : IEBFLogChannel(EEBFLogChannelConsole) {}
    virtual ~CEBFLogChannelConsole() {}

    EEBFResult Out(const char* aStr) override {
        std::cout << aStr;
        return EEBFResOk;
    }
};

class CEBFLogChannelCSVFile;
class CEBFLogChannelFile : public IEBFLogChannel {
public:
    CEBFLogChannelFile(const char* aFileName,
                       EEBFLogChannel aType = EEBFLogChannelFile)
        : IEBFLogChannel(aType)
        , mFileName(aFileName)
        , mFile(new std::fstream) {}
    virtual ~CEBFLogChannelFile() {}

    EEBFResult Init() override;
    const std::string& FileName() const { return mFileName; }
    bool operator==(const IEBFLogChannel& aInstance) const override {
        bool ret = false;

        try {
            const auto& castedChannel =
                dynamic_cast<const CEBFLogChannelFile&>(aInstance);

            ret = IEBFLogChannel::operator==(aInstance) &&
                  mFileName == castedChannel.FileName();
        } catch (const std::bad_cast&) {}

        return ret;
    }

    EEBFResult Out(char const* aStr) override;

protected:
    const std::string mFileName;
    mutable std::mutex mMtx;
    std::unique_ptr<std::fstream> mFile;
};

class CEBFLogChannelCSVFile : public CEBFLogChannelFile {
public:
    CEBFLogChannelCSVFile(const char* aFileName, char aSeparator)
        : CEBFLogChannelFile(aFileName, EEBFLogChannelCSVFile)
        , mSeparator(aSeparator) {}
    virtual ~CEBFLogChannelCSVFile() {}

    EEBFResult Out(char const* aStr) override;

protected:
    const char mSeparator;
};

class CEBFLogChannelUART : public IEBFLogChannel {
public:
    CEBFLogChannelUART(const std::string& aPortName, uint32_t aBaudRate)
        : IEBFLogChannel(EEBFLogChannelUART)
        , mPortName(aPortName)
        , mBaudRate(aBaudRate)
        , mHandle(nullptr)
        , mFd(-1) {}
        virtual ~CEBFLogChannelUART() {
        close();
    }

    EEBFResult Init() override;
    const std::string& PortName() const { return mPortName; }
    bool operator==(const IEBFLogChannel& aInstance) const override {
        bool ret = false;

        try {
            const auto& castedChannel =
                dynamic_cast<const CEBFLogChannelUART&>(aInstance);

            ret = IEBFLogChannel::operator==(aInstance) &&
                  mPortName == castedChannel.PortName();
        } catch (const std::bad_cast&) {}

        return ret;
    }
    bool operator==(const CEBFLogChannelUART& aInstance) const {
        return IEBFLogChannel::operator==(aInstance) &&
               mPortName == aInstance.mPortName;
    }

    EEBFResult Out(char const* aStr) override;

protected:
    void close();

protected:
    std::string mPortName;
    uint32_t mBaudRate = 0;
    void* mHandle = nullptr;
    int mFd = -1;
};

}  // namespace ebf

#endif  // CEBFLOGCHANNEL_HPP
