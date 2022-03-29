#include "nats_center.h"

namespace xbrother {
namespace xboard {

NatsCenter::NatsCenter() { m_clientMgr = std::make_shared<NatsClientMgr>(); }
NatsCenter::~NatsCenter() { FreeNorth(); }

int NatsCenter::InitNorth(INorthPlatform* pl) {
  m_pl = pl;
  Info("InitNorth begin");
  if (!InitSubSpotValue()) {
    return NORTH_CREATE_ERROR;
  }

  StartThreads();
  return SUCCESS_X;
}

bool NatsCenter::InitSubSpotValue() {
  if (m_pl != nullptr) {
    int ret = m_pl->SubscribeValue(m_valueQueue);
    if (ret != 0) {
      Error("SubscribeValue failed:{}", getErrMsg(ret));
      return false;
    }
    Info("InitSubSpotValue success");
  } else {
    Error("InitSubSpotValue error, m_pl is null");
  }
  return true;
}

void NatsCenter::StartThreads() {
  Info("{}", __FUNCTION__);
  m_runSpotValue = true;
  std::thread thread_recv_spotvalue(&NatsCenter::RecvSpotValue, this);
  thread_recv_spotvalue.detach();
}

void NatsCenter::StopThreads() {
  Info("{}", __FUNCTION__);
  std::lock_guard<std::mutex> lock(m_mutex);
  m_runSpotValue = false;
}

int NatsCenter::FreeNorth() {
  Info("{}", __FUNCTION__);
  StopThreads();
  for (auto client : m_clientMgr->GetAllClient()) {
    client.second->Stop();
  }
  return 0;
}

void NatsCenter::RecvSpotValue() {
  Info("{} running", __FUNCTION__);
  bool hasValue = false;
  int recvCount = 0;
  int listsize = 0;
#ifdef PUSHDIRECT
  // uintptr_t bvPtr;
  // uintptr_t svsPtr;
  std::shared_ptr<SpotValueWrapper> wrapper;
#else
  int size = 0;
  std::string data;
  SpotValue boardInfo;
  std::vector<SpotValue> spotValues;
  PushValueReq request;
#endif

  while (m_runSpotValue) {
#ifdef PUSHDIRECT
    hasValue = m_valueQueue->Pop(wrapper);
    listsize = m_valueQueue->Size();
#else
    hasValue = m_valueQueue->Pop(data);
#endif

    if (hasValue) {
      recvCount++;
#ifndef PUSHDIRECT
      //解包队列数据，如果失败丢弃数据
      if (!request.ParseFromString(data)) {
        Error("ParseFromString failed");
        continue;
      }

      //转成内部结构
      SpotValue_Proto2Agent(request.board(), &boardInfo);
      size = request.spots_size();
      spotValues.resize(size);
      for (int i = 0; i < size; ++i) {
        SpotValue_Proto2Agent(request.spots(i), &spotValues[i]);
      }

#endif

#ifdef PUSHDIRECT
      if (recvCount % 50 == 0) {
        Info("==>RecvSpotValue list size:{}, resource_id:{}, spotvalue size:{}", listsize, wrapper->boardinfo->resource_id, wrapper->spotvalues->size());
      }

      PushValue(wrapper->boardinfo, wrapper->spotvalues);
#else
      PushValue(boardInfo, spotValues);
#endif
    }

#ifdef PUSHDIRECT
    // if (boardInfo) delete boardInfo;
    // if (spotValues) delete spotValues;
#endif

    if (!hasValue) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
  }
  //退订
  m_pl->UnSubscribeValue(m_valueQueue);
}

void NatsCenter::PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body) {
  std::string data = NorthUtil::EncodeByRapidJson(header, body);
  for (auto client : m_clientMgr->GetAllClient()) {
    if (body->size() > 0) {
      client.second->PushValue(data, header->resource_id, (*body)[0].status, (*body)[0].timestamp);
    }
  }
}

std::shared_ptr<TNorthOption> NatsCenter::TransterOption(const XnorthOption& option) {
  if (option.guid() == "") {
    Error("TransterOption error, guid is empty");
    return nullptr;
  }

  std::shared_ptr<TNorthOption> natsOption = std::make_shared<TNorthOption>();
  std::vector<std::string> ipVec;
  util::SplitString(option.target(), ":", ipVec);
  if (ipVec.size() >= 2) {
    natsOption->sIp = ipVec[0];
    natsOption->port = std::atoi(ipVec[1].c_str());
  } else {
    natsOption->sIp = ipVec[0];
    natsOption->port = 4222;
    Warn("{} error ip:{}, use default port 6700", __FUNCTION__, option.target());
  }
  natsOption->sGuid = option.guid();
  natsOption->sName = option.name();
  natsOption->needBreakCache = option.breakpoint();
  natsOption->needTimingPush = option.timingpush();
  natsOption->dMaxCache = option.continuetime();      //单位天
  natsOption->iPushInterval = option.pushinterval();  //单位分钟
  std::cout << "option desc:" << natsOption->ToString() << std::endl;
  Info("clientOption:{}", natsOption->ToString());
  return natsOption;
}

void NatsCenter::PushValue(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue) {
  std::string data = NorthUtil::EncodeByRapidJson(boardInfo, spotValue);
  if (data != "") {
    auto clientMap = m_clientMgr->GetAllClient();
    for (auto& client : clientMap) {
      client.second->PushValue(data, boardInfo.resource_id, spotValue[0].status, spotValue[0].timestamp);
    }
  } else {
    Errorf("%s failed, EncodeByRapidJson error", __FUNCTION__);
  }
}

int NatsCenter::AddOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto mqttOpt = TransterOption(option);
  auto client = m_clientMgr->GetClient(mqttOpt);
  if (client == nullptr) {
    //如果是断点续传 需要检查是否插了TF卡
    if (option.breakpoint() == 1) {
      if (!NorthUtil::CheckTF()) {
        return 1;
      }
    }
    if (m_clientMgr->AddClient(mqttOpt)) {
      Info("AddClient success");
      return 0;
    }
  } else {
    Error("{} client already have, guid:{}", __FUNCTION__, mqttOpt->sGuid);
  }
  return 1;
}

int NatsCenter::UpdateOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto mqttOpt = TransterOption(option);
  if (mqttOpt == nullptr) return 1;
  auto client = m_clientMgr->GetClient(mqttOpt);
  if (client == nullptr) {
    return AddOption(option);
  } else {
    // client->SetOption(mqttOpt);
    return 0;
  }
}

int NatsCenter::DeleteOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto client = m_clientMgr->GetClient(TransterOption(option));
  if (client != nullptr) {
    return m_clientMgr->DeClient(TransterOption(option));
  } else {
    Error("{} error: this client is not exist, addr:{}", __FUNCTION__, option.target());
    return 1;
  }
  return 0;
}

int NatsCenter::StartOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  return 0;
}

int NatsCenter::StopOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  return 0;
}

}  // namespace xboard
}  // namespace xbrother