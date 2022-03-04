#include "nats_center.h"

namespace xbrother {
namespace xboard {

NatsCenter::NatsCenter() { m_clientMgr = std::make_shared<NatsClientMgr>(); }
NatsCenter::~NatsCenter() { std::cout << "~NatsCenter()" << std::endl; }

int NatsCenter::InitNorth(INorthPlatform* pl) {
  m_pl = pl;
  return 0;
}

int NatsCenter::FreeNorth() { return 0; }

int NatsCenter::PushValue(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue) {
  std::string data = NorthUtil::EncodeByRapidJson(boardInfo, spotValue);
  return 0;
  //std::string data = "123";
  if (data != "") {
    auto clientMap = m_clientMgr->GetAllClient();
    for (auto& client : clientMap) {
      bool ret = client.second->push(data);
      if (ret == false) {
        Errorf("%s failed, this client addr", __FUNCTION__);
      }
    }
  } else {
    Errorf("%s failed, EncodeByRapidJson error", __FUNCTION__);
    return -1;
  }
  return 0;
}

int NatsCenter::AddOption(const XnorthOption& option) {
  std::cout<<__FUNCTION__<<std::endl;
  auto client = m_clientMgr->GetClient(option);
  if (client == nullptr) {
    return m_clientMgr->AddClient(option);

  } else {
    Errorf("%s failed, this client already exist, addr:%s", __FUNCTION__, option.target());
    return -1;
  }
}

// int NatsCenter::UpdateOption(const XnorthOption& option) { return 0; }

int NatsCenter::DeleteOption(const XnorthOption& option) {
  auto client = m_clientMgr->GetClient(option);
  if (client != nullptr) {
    return m_clientMgr->DeClient(option);
  } else {
    Errorf("%s failed, this client is not exist, addr:%s", __FUNCTION__, option.target());
    return -1;
  }
  return 0;
}

// int NatsCenter::StartOption(const XnorthOption& option) { return 0; }

// int NatsCenter::StopOption(const XnorthOption& option) { return 0; }

}  // namespace xboard
}  // namespace xbrother