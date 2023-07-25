#include "nats_center.h"

#include <future>

#include "north/common/blob_file_mgr.h"
namespace xbrother {
namespace xboard {

thread_local ValpkgBundle4Nats NatsCenter::valbd;
thread_local uint64_t NatsCenter::spotCount_ = 0;
thread_local uint64_t NatsCenter::timestamp = 0;
thread_local uint64_t NatsCenter::timestamp_ms = 0;
thread_local uint64_t NatsCenter::buffSize_ = 0;
thread_local uint64_t NatsCenter::lastBuffSize_ = 0;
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
    for (int i = 0; i < 10; i++) {
      std::shared_ptr<xbrother::IQueue> ptr;
      m_valueQueues.push_back(ptr);
    }

    int ret = m_pl->SubscribeValues(m_valueQueues);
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
  for (int i = 0; i < 10; i++) {
    std::thread thread_recv_spotvalue([this, i]() {
      RecvSpotValueByQueIndex(i);
    });
    thread_list[i] = std::move(thread_recv_spotvalue);
  }
}

void NatsCenter::StopThreads() {
  Info("{}", __FUNCTION__);
  std::lock_guard<std::mutex> lock(m_mutex);
  m_runSpotValue = false;
  for (int i = 0; i < 10; i++) {
    if (thread_list[i].joinable()) {
      thread_list[i].join();
    }
  }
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
  wrapper_vec.reserve(5000);
  int index = 0;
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
      if (recvCount % 5000 == 0 || recvCount == 1) {
        ++index;
        Info(
            "======>RecvSpotValue list size:{}，recvCount:{}",
            listsize, recvCount);

        // std::thread th([this, wrapper_vec_cp = wrapper_vec, index]() {
        //   Info("======>thread:{} Push 5000 wrapper start!", index);

        //   PushValue(wrapper_vec_cp);

        //   Info("======>thread:{} Push 5000 wrapper finished!", index);
        // });
        // th.detach();
        std::async(std::launch::async, [this, wrapper_new = wrapper_vec, index]() {
          Info("======>thread:{} Push 5000 wrapper start!", index);
          // PushValue(wrapper_new);
          Info("======>thread:{} Push 5000 wrapper finished!", index);
        });
        wrapper_vec.clear();
      }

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

void NatsCenter::RecvSpotValueByQueIndex(int index) {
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

  while (true) {
#ifdef PUSHDIRECT
    hasValue = m_valueQueues[index]->Pop(wrapper);
    listsize = m_valueQueues[index]->Size();
#else
    hasValue = m_valueQueues[index]->Pop(data);
#endif

    if (hasValue) {
      recvCount++;

#ifdef PUSHDIRECT

      if (recvCount % 5000 == 0 || recvCount == 1) {
        Info(
            "======>RecvSpotValue list size:{}，list index:{} ,recvCount:{}",
            listsize, index, recvCount);
      }

      PushValue(wrapper->boardinfo, wrapper->spotvalues, index);
#else
      PushValue(boardInfo, spotValues);
#endif
    }

#ifdef PUSHDIRECT
    // if (boardInfo) delete boardInfo;
    // if (spotValues) delete spotValues;
#endif

    if (!hasValue) {
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
  }
  //退订
  // m_pl->UnSubscribeValue(m_valueQueue);
}

void NatsCenter::PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body) {
  std::string data = NorthUtil::EncodeByJson(header, body);
  // for (auto client : m_clientMgr->GetAllClient()) {
  //   std::lock_guard<std::mutex> lock_(m_mutex_client);

  //  // client.second->PushValue(data);
  //   logger->LogPrint(client.first, header, body);
  // }
}

void NatsCenter::PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body, int index) {
  AddSpot(header, body);
  //std::lock_guard<std::mutex> lck_(m_mutex_time);
  spotCount_ += body->size();

  auto now_ms = std::chrono::time_point_cast<std::chrono::milliseconds>(std::chrono::system_clock::now()).time_since_epoch().count();
  auto now = std::time(nullptr);
  if (now - timestamp >= 1) {
    timestamp = now;
    OpError("{} Spots pushed in nats , buff size:{} M ", spotCount_, (buffSize_ - lastBuffSize_) / (1024 * 1024));

    lastBuffSize_ = buffSize_;
  }
  if (now_ms - timestamp_ms > 10) {
    timestamp_ms = now_ms;
    auto data = Encode();
    client_arr[index]->PushValue(data);
    buffSize_ += data.size();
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
    for (int i = 0; i < 10; i++) {
      auto option_cp = option;
      auto id_new = option_cp.id();
      option_cp.set_id(std::to_string(std::stoi(id_new) + i));
      AddOption(option_cp);
      auto mqttOpt_cp = TransterOption(option_cp);
      client_arr[i] = m_clientMgr->GetClient(mqttOpt_cp);
      client_arr[i]->SetSubject("xboard.slots." + std::to_string(i));
    }
    return 0;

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

void NatsCenter::AddSpot(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body) {
  auto brdVal = valbd.add_spots();
  brdVal->set_resource_id(header->resource_id);
  brdVal->set_timestamp(header->timestamp);

  if (header->status == XbrotherStatus::Normal) {
    brdVal->set_val_is_nan(false);
    brdVal->set_val(static_cast<int>(header->status));
    brdVal->set_is_str(false);
  } else {
    brdVal->set_val_is_nan(true);
  }

  brdVal->set_status(static_cast<ResourceStatus>(header->status));
  brdVal->set_quality(header->quality);

  for (const auto& spot : *body) {
    auto sp = valbd.add_spots();
    sp->set_resource_id(spot.resource_id);
    sp->set_timestamp(spot.timestamp);
    sp->set_timestamp_ms(spot.time_ms);

    if (spot.status == XbrotherStatus::Normal) {
      sp->set_val_is_nan(false);
      try {
        sp->set_val(std::stod(spot.value));
        sp->set_is_str(false);
      } catch (const std::exception& e) {
        sp->set_is_str(true);
        sp->set_str(spot.value);
      }

    } else {
      sp->set_val_is_nan(true);
    }
    sp->set_status(static_cast<ResourceStatus>(spot.status));
    sp->set_quality(spot.quality);
  }
}

std::string NatsCenter::Encode() {
  auto buff = valbd.SerializeAsString();
  //valbd.clear_spots();
  valbd.Clear();
  return buff;
}
}  // namespace xboard
}  // namespace xbrother