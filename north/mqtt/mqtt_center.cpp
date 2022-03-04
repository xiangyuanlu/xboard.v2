#include "mqtt_center.h"

namespace xbrother {
namespace xboard {

MqttCenter::MqttCenter() { m_clientMgr = std::make_shared<MqttClientMgr>(); }
MqttCenter::~MqttCenter() { std::cout << "~MqttCenter()" << std::endl; }

int MqttCenter::InitNorth(INorthPlatform* pl) {
  m_pl = pl;
  return 0;
}

int MqttCenter::FreeNorth() { return 0; }

int MqttCenter::PushValue(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue) {
  auto dataVec = NorthUtil::EncodeByProtobufVec(boardInfo, spotValue);
  for (auto& data : dataVec) {
    if (data != "") {
      auto clientMap = m_clientMgr->GetAllClient();
      for (auto& client : clientMap) {
        bool ret = client.second->PushValue(data);
        if (ret == false) {
          Errorf("%s failed, this client addr", __FUNCTION__);
        }
      }
    } else {
      Errorf("%s failed, EncodeByProtobuf error", __FUNCTION__);
      return 1;
    }
  }
  /*   auto data = NorthUtil::EncodeByProtobuf(boardInfo, spotValue);
    //auto data = "123";
        if (data != "") {
        auto clientMap = m_clientMgr->GetAllClient();
        for (auto& client : clientMap) {
          bool ret = client.second->PushValue(data);
          if (ret == false) {
            Errorf("%s failed, this client addr", __FUNCTION__);
          }
        }
      } else {
        Errorf("%s failed, EncodeByProtobuf error", __FUNCTION__);
        return 1;
      } */
  return 0;
}

int MqttCenter::PushResource(const BoardInfo& resource) { return 0; }

int MqttCenter::PushResource2() {
  std::cout << "PushResource2" << std::endl;
  std::string data = NorthUtil::EncodeResourceByProtobuf();
  auto clientMap = m_clientMgr->GetAllClient();
  for (auto& client : clientMap) {
    bool ret = client.second->PushResource(data);
    if (ret == false) {
      Errorf("%s failed, this client addr", __FUNCTION__);
    }
  }
  return 0;
}

int MqttCenter::AddOption(const XnorthOption& option) {
  auto client = m_clientMgr->GetClient(option);
  if (client == nullptr) {
    return m_clientMgr->AddClient(option);
  } else {
    Errorf("%s failed, this client already exist, addr:%s", __FUNCTION__, option.target());
    return -1;
  }
}

// int MqttCenter::UpdateOption(const XnorthOption& option) { return 0; }

int MqttCenter::DeleteOption(const XnorthOption& option) {
  auto client = m_clientMgr->GetClient(option);
  if (client != nullptr) {
    return m_clientMgr->DeClient(option);
  } else {
    Errorf("%s failed, this client is not exist, addr:%s", __FUNCTION__, option.target());
    return -1;
  }
  return 0;
}

// int MqttCenter::StartOption(const XnorthOption& option) { return 0; }

// int MqttCenter::StopOption(const XnorthOption& option) { return 0; }

int MqttCenter::Control(const std::string& spot_id, const std::string& value) {
  std::cout << "MqttCenter::Control" << std::endl;
  return 0;
}

int MqttCenter::GetResource() {
  //等平台框架提供
  std::cout << "MqttCenter::GetResource" << std::endl;
  return 0;
}

}  // namespace xboard
}  // namespace xbrother