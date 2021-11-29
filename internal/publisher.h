#pragma once

#include <memory>
#include <vector>
#include <string>

namespace xbrother {
namespace publisher {
class IBoardInfo {
  public:
    IBoardInfo() {};

    virtual ~IBoardInfo() {};

    virtual std::string GetResource() const = 0;

    virtual std::uint8_t GetStatus() const  = 0;

    virtual std::int64_t GetTimestamp() const = 0;
};

class ISpotInfo {
  public:
    ISpotInfo() {};

    virtual ~ISpotInfo() {};

    virtual std::string GetName() = 0;

    virtual std::string GetResource() = 0;

    virtual int GetID()=0;

    virtual std::string GetValue() = 0;

    virtual uint8_t GetStatus() = 0;

    virtual float GetQuality() = 0;

    virtual int64_t GetTimestamp() = 0;

    virtual int GetCommandID() { return 0;};
};

class IPublisher {
  public:
    IPublisher() {};

    virtual ~IPublisher() {};

    virtual bool
    PublishData(const IBoardInfo *board, const std::vector <std::shared_ptr<ISpotInfo>> &spots) = 0;
};
} // namespace publisher
} // namespace xbrother

