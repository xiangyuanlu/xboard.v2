#pragma once

#include <memory>
#include <vector>
#include <string>

namespace xbrother {
namespace publisher {

class IPublisher {
  public:
    IPublisher() {};

    virtual ~IPublisher() {};

    virtual bool
    PublishData(const BoardStatus *boardstatus, const std::vector <std::shared_ptr<SpotValue>> &spots) = 0;
};
} // namespace publisher
} // namespace xbrother

