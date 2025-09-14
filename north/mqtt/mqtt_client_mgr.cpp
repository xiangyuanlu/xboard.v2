#include "mqtt_client_mgr.h"

namespace xbrother {
namespace xboard {
MqttClientMgr::MqttClientMgr(/* args */) {}

MqttClientMgr::~MqttClientMgr() {}

bool MqttClientMgr::AddClient(std::shared_ptr<TNorthOption> option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  std::shared_ptr<MqttClient> client = std::make_shared<MqttClient>(option);
  if (client->Init() && client->Connect()) {
    client->Start();
    m_mapAddr2client[option->sGuid] = client;
    return true;
  } else {
    Error("{} client init or connect failed, option:{}", __FUNCTION__, option->ToString());
  }

  return false;
}

bool MqttClientMgr::DeClient(std::shared_ptr<TNorthOption> option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto iter = m_mapAddr2client.find(option->sGuid);
  if (iter->second != nullptr) {
    iter->second->RemoveBreakCacheDir();
    m_mapAddr2client.erase(option->sGuid);
    return true;
  } else {
    Error("{} can not find this option:{}", __FUNCTION__, option->ToString());
  }
  return false;
}

std::shared_ptr<MqttClient> MqttClientMgr::GetClient(std::shared_ptr<TNorthOption> option) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto iter = m_mapAddr2client.find(option->sGuid);
  if (iter != m_mapAddr2client.end()) {
    return iter->second;
  }
  return nullptr;
}

std::shared_ptr<MqttClient> MqttClientMgr::GetClient(const std::string& id) {
  std::lock_guard<std::mutex> lock(m_mutex);
  auto iter = m_mapAddr2client.find(id);
  if (iter != m_mapAddr2client.end()) {
    return iter->second;
  }
  return nullptr;
}

std::unordered_map<std::string, std::shared_ptr<MqttClient>>& MqttClientMgr::GetAllClient() { return m_mapAddr2client; }

void MqttClientMgr::ClearClient() {
  Info("ClearClient");
  std::lock_guard<std::mutex> lock(m_mutex);
  m_mapAddr2client.clear();
}

}  // namespace xboard
}  // namespace xbrother