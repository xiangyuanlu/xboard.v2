#include "nats_center.h"

#include <future>

#include "north/common/blob_file_mgr.h"
namespace xbrother {
namespace xboard {

NatsCenter::NatsCenter() {
  m_clientMgr = std::make_shared<NatsClientMgr>();
  logger = std::make_shared<DebugLogger>();
}
NatsCenter::~NatsCenter() { FreeNorth(); }

int NatsCenter::InitNorth(INorthPlatform* pl) {
  m_pl = pl;
  if (!InitSubSpotValue()) {
    return NORTH_CREATE_ERROR;
  }

  StartThreads();
  Info("InitNorth success");
  return SUCCESS_X;
}

bool NatsCenter::InitSubSpotValue() {
  if (m_pl != nullptr) {
    int ret = m_pl->SubscribeValue(m_valueQueue);
    if (ret == 0) {
      return true;
    }
    Error("SubscribeValue failed:{}", getErrMsg(ret));
  }
  Error("InitSubSpotValue error, m_pl is null");
  return false;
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
  m_clientMgr->ClearClient();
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
  std::vector<std::shared_ptr<SpotValueWrapper>> wrapper_vec;
  wrapper_vec.reserve(10000);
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
      wrapper_vec.push_back(std::move(wrapper));
      if (recvCount % 10000 == 0 || recvCount == 1) {
        Info(
            "======>RecvSpotValue list size:{}，recvCount:{}",
            listsize, recvCount);

        std::thread th([this, wrapper_vec_cp = wrapper_vec]() {
          Info("======>Push 10000 wrapper start!");
          for (const auto& w : wrapper_vec_cp) {
            PushValue(w->boardinfo, w->spotvalues);
          }
          Info("======>Push 10000 wrapper finished!");
        });
        th.detach();
        wrapper_vec.clear();
      }

      //std::async(std::launch::async, [this, wrapper_new = std::move(wrapper)]() { PushValue(wrapper_new->boardinfo, wrapper_new->spotvalues); });
      //  PushValue(wrapper->boardinfo, wrapper->spotvalues);
#else
      PushValue(boardInfo, spotValues);
#endif
    }

#ifdef PUSHDIRECT
    // if (boardInfo) delete boardInfo;
    // if (spotValues) delete spotValues;
#endif

    if (!hasValue) {
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
  }
  //退订
  m_pl->UnSubscribeValue(m_valueQueue);
}

void NatsCenter::PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body) {
  std::string data = NorthUtil::EncodeByJson(header, body);
  for (auto client : m_clientMgr->GetAllClient()) {
    std::lock_guard<std::mutex> lock_(m_mutex_client);
    client.second->PushValue(data);
    logger->LogPrint(client.first, header, body);
  }
}

std::shared_ptr<TNorthOption> NatsCenter::TransterOption(const XnorthOption& option) {
  if (option.guid() == "" || option.id() == "") {
    Error("TransterOption error, guid or id is empty");
    return nullptr;
  }

  std::shared_ptr<TNorthOption> natsOption = std::make_shared<TNorthOption>();
  natsOption->sId = option.id();
  natsOption->sIp = option.target();
  natsOption->sGuid = option.guid();
  natsOption->sName = option.name();
  natsOption->needBreakCache = option.breakpoint();
  natsOption->needTimingPush = option.timingpush();
  natsOption->dMaxCache = option.continuetime();      //单位天
  natsOption->iPushInterval = option.pushinterval();  //单位分钟
  Info("clientOption:{}", natsOption->ToString());
  return natsOption;
}

int NatsCenter::AddOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto mqttOpt = TransterOption(option);
  auto client = m_clientMgr->GetClient(mqttOpt);
  if (client == nullptr) {
    if (m_clientMgr->AddClient(mqttOpt)) {
      Info("AddClient success, client id:{}", mqttOpt->sId);
      return 0;
    }
  } else {
    Error("AddClient error, this client is not exist, clientOption:{}", mqttOpt->ToString());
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
    Error("UpdateOption error, this client is not exist, clientOption:{}", mqttOpt->ToString());
  }
  return 1;
}

int NatsCenter::DeleteOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto mqttOpt = TransterOption(option);
  if (mqttOpt == nullptr) return 1;
  auto client = m_clientMgr->GetClient(mqttOpt);
  if (client != nullptr) {
    if (m_clientMgr->DeClient(mqttOpt)) {
      Info("DeleteOption success, client id:{}", mqttOpt->sId);
      return 0;
    }
  } else {
    Error("DeleteOption error, this client is not exist, clientOption:{}", mqttOpt->ToString());
  }
  return 1;
}

int NatsCenter::StartOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  return 0;
}

int NatsCenter::StopOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  return 0;
}
int NatsCenter::AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params, std::string& result) {
  // Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto mqttOpt = TransterOption(option);
  if (mqttOpt == nullptr) return 1;

  int rc = 0;
  std::string ip = "127.0.0.1";

  std::vector<std::string> sp;
  int port = 6950;
  util::SplitString(mqttOpt->sGuid, ":", sp);
  try {
    ip = sp.front();
    port = std::stoi(sp.back());
  } catch (const std::exception& e) {
    Error("Blob port format is wrong :{}  {}", mqttOpt->sGuid, sp.back());
  }
  Info("Blob-ip:{},Blob-port:{} ,params:{}", ip, port, params);
  if (url == "open") {
    rc = BlobFlieMgr::Instance().open(ip, port, mqttOpt->sGuid, params);
  } else if (url == "close") {
    rc = BlobFlieMgr::Instance().close(params, ip);
  } else if (url.find("write") != string::npos) {
    rc = BlobFlieMgr::Instance().write(url, params, ip);
  }

  return rc;
}

int NatsCenter::DebugConnectionNorth(std::string& params) {
  Info("start debug");
  std::unordered_map<std::string, std::string> paramMap;
  util::SplitStringToMap(params, ";", "=", paramMap);
  std::string rid, ts;
  int tsInt = 1;
  if (paramMap.find("rid") != paramMap.end() && paramMap.find("ts") != paramMap.end()) {
    rid = paramMap["rid"];
    ts = paramMap["ts"];
  } else {
    Error("debug param is wrong :{}", params);
    return -1;
  }
  try {
    tsInt = std::stoi(ts);
  } catch (const std::exception& e) {
    Error("debug param is wrong :{}", params);
    tsInt = 1;
  }
  Info("start debug rid:{}", rid);
  logger->StartDebug(rid, tsInt);
  return 0;
}
}  // namespace xboard
}  // namespace xbrother