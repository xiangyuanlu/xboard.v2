//
// Created by zhangyongchang on 2020/2/26.
//

#include "metric_data_transfer.h"


#include "lib/types/error_code.h"

namespace xbrother {
namespace xboard {
MetricDataTransfer::MetricDataTransfer() {

}

MetricDataTransfer::~MetricDataTransfer() {

}

int MetricDataTransfer::RegistryDataSubscriber(const std::string &app_name,
                                               const std::shared_ptr<publisher::IPublisher> &pub) {
  if (subscriber_.find(app_name) != subscriber_.end() || pub == nullptr) {
    return REGISTERED_ERROR;
  }
  subscriber_[app_name] = pub;
  return SUCCESS_X;
}

int MetricDataTransfer::UnregisterDataSubscriber(const std::string &app_name) {
  if (subscriber_.find(app_name) != subscriber_.end()) {
    return subscriber_.erase(app_name);
  }
  return SUCCESS_X;
}

bool MetricDataTransfer::PublishData(const xbrother::publisher::IBoardInfo *board,
                                     const std::vector<std::shared_ptr<publisher::ISpotInfo>> &spots) {
  for (auto item: subscriber_) {
    if (item.second != nullptr) {
      item.second->PublishData(board, spots);
    }
  }
  return true;
}

} //xboard
} //xbrother