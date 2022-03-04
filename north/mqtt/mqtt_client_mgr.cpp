#include "mqtt_client_mgr.h"

namespace xbrother {
namespace xboard {
MqttClientMgr::MqttClientMgr(/* args */) {}

MqttClientMgr::~MqttClientMgr() {}

int MqttClientMgr::AddClient(const XnorthOption& option) {
  std::cout << "MqttClientMgr::AddClient ip:"<< option.target()<< std::endl;
  int ret = 1;
  //加锁
  std::lock_guard<std::mutex> lock(m_mutex);
  std::shared_ptr<MqttClient> client = std::make_shared<MqttClient>();
  std::vector<std::string> ipVec;
  xbrother::util::SplitString(option.target(), ":", ipVec);
  if (ipVec.size() > 1) {
    ret = client->Init(option.guid(), ipVec[0], std::atoi(ipVec[1].c_str()), option.name());
    m_mapAddr2client[option.target()] = client;
  }
  else{
    Error("[%s] addr error,ip:%s", option.target());
  }
  return ret;
}

int MqttClientMgr::DeClient(const XnorthOption& option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto iter = m_mapAddr2client.find(option.target());
  if (iter->second != nullptr) {
    m_mapAddr2client.erase(option.target());
    return 0;
  }
  else{
    Error("[%s] can not find this target:%s", __FUNCTION__, option.target());
  }
  return -1;
}

std::shared_ptr<MqttClient> MqttClientMgr::GetClient(const XnorthOption& option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto iter = m_mapAddr2client.find(option.target());
  if (iter != m_mapAddr2client.end()) {
    return iter->second;
  }
  return nullptr;
}

std::unordered_map<std::string, std::shared_ptr<MqttClient>>& MqttClientMgr::GetAllClient() { return m_mapAddr2client; }

}  // namespace xboard
}  // namespace xbrother