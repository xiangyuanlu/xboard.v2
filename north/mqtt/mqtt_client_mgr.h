#pragma once

#include <iostream>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#include "internal/pkg/proto/north/north.pb.h"
#include "mqtt_client.h"
#include "pkg/util/log/log.h"
#include "pkg/util/strings/x_split.h"

using internal::pkg::proto::north::XnorthOption;

namespace xbrother {
namespace xboard {

class MqttClient;
//负责管理连接
class MqttClientMgr {
  private:
  // key: target
  std::unordered_map<std::string, std::shared_ptr<MqttClient>> m_mapAddr2client;
  std::mutex m_mutex;

  public:
  MqttClientMgr(/* args */);
  ~MqttClientMgr();

  int AddClient(const XnorthOption& option);
  int DeClient(const XnorthOption& option);
  std::shared_ptr<MqttClient> GetClient(const XnorthOption& option);
  std::unordered_map<std::string, std::shared_ptr<MqttClient>>& GetAllClient();
};

}  // namespace xboard
}  // namespace xbrother
