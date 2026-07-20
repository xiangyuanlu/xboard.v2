#include "nats_center.h"

#include "nlohmann/json.hpp"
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

  // todo 需要读配置文件获取以下数据
  m_pool = nullptr;
  m_isNewVersion = false;
  m_topicCount = 10;
  m_timeInterval = 10;
  m_maxThread = 20;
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
  int64_t recvCount = 0;
  int listsize = 0;
  int indexCount = 0;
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
      // if (recvCount % 3000 == 0 || recvCount == 1) {
      //  Info(
      //      "==>RecvSpotValue list size:{}, resource_id:{}, spotvalue "
      //      "size:{}，recvCount:{}",
      //      listsize, wrapper->boardinfo->resource_id, wrapper->spotvalues->size(), recvCount);
      //}
      if (m_isNewVersion) {
        //丢到线程池区处理
        int index = (indexCount % m_topicCount);
        if (++indexCount > m_topicCount) indexCount = 0;
        auto it = m_reid2ValIndex.find(wrapper->boardinfo->resource_id);
        if (it == m_reid2ValIndex.end()) {
          m_reid2ValIndex[wrapper->boardinfo->resource_id] = index;
        } else {
          index = it->second;
        }
        if (m_pool) {
          m_pool->enqueue(&NatsCenter::ProcessSpotVaule, this, wrapper->boardinfo, wrapper->spotvalues, index);
        } else {
          Error("thread pool create error");
        }
      } else {
        PushValue(wrapper->boardinfo, wrapper->spotvalues);
      }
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
    client.second->PushValue(data);
    logger->LogPrint(client.first, header, body);
  }
}

void NatsCenter::ProcessSpotVaule(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body,
                                  int index) {
  if (m_vecNatsClient.empty() || index >= m_vecNatsClient.size()) {
    Error("nats send spot value error. m_vecNatsClient size={},index={}", m_vecNatsClient.size(), index);
    return;
  }
  std::lock_guard<std::mutex> lock(*m_vecValLock[index]);
  AppendSpot(header, body, index);
  m_threadSpotCount[index] += body->size() + 1;
  // spotCount_ += body->size();

  auto now_ms = std::chrono::time_point_cast<std::chrono::milliseconds>(std::chrono::system_clock::now())
                    .time_since_epoch()
                    .count();
  auto now = std::time(nullptr);
  if (now - timestamp >= 10) {
    timestamp = now;
    // OpError("1 s push {} spot add to buff index:{}, buff size:{} M , {} b.", m_threadSpotCount[index], index,
    //         (buffSize_ - lastBuffSize_) / (1024 * 1024), (buffSize_ - lastBuffSize_));

    lastBuffSize_ = buffSize_;
    m_threadSpotCount[index] = 0;
  }
  auto curSpotCount = body->size();
  //if (now_ms - timestamp_ms > m_timeInterval) {
    timestamp_ms = now_ms;
    // auto data = Encode2PB();
    auto data = m_vecVal[index].SerializeAsString();
    m_vecVal[index].Clear();
    m_vecNatsClient[index]->PushValueNew(data);
    buffSize_ += data.size();
  //}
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
  std::thread upThread([mqttOpt, option, this]{
    auto client = m_clientMgr->GetClient(mqttOpt);
    if (client == nullptr) {
      if (m_isNewVersion) {
        for (int i = 0; i < m_topicCount; i++) {
          auto option_cp = option;
          auto id_new = option_cp.id();
          id_new.append(std::to_string(i));
          // option_cp.set_id(std::to_string(std::stoi(id_new) + i));
          option_cp.set_id(id_new);
          AddOption(option_cp);
          auto mqttOpt_cp = TransterOption(option_cp);
          m_vecNatsClient.emplace_back(m_clientMgr->GetClient(mqttOpt_cp));
          m_vecNatsClient.back()->SetSubject("xboard.slots." + std::to_string(i));
          m_vecVal.emplace_back(ValpkgBundle4Nats());
          m_vecValLock.emplace_back(std::make_unique<std::mutex>());
          m_threadSpotCount.emplace_back(0);
        }
        if (m_pool == nullptr) {
          m_pool = std::make_shared<ThreadPool>(m_maxThread);
          Info("nats create {} thread for push value", m_maxThread);
        }
        return;
      }
      AddOption(option);
    } else {
      Error("UpdateOption error, this client is not exist, clientOption:{}", mqttOpt->ToString());
  }});
  upThread.detach();
  return 0;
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
int NatsCenter::AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                                std::string& result) {
  // Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto mqttOpt = TransterOption(option);
  if (mqttOpt == nullptr) return 1;

  int rc = 0;
  std::string ip = "127.0.0.1";

  std::vector<std::string> sp;
  int port = 8095;
  util::SplitString(mqttOpt->sGuid, ":", sp);
  try {
    ip = sp.front();
    port = std::stoi(sp.back());
  } catch (const std::exception& e) {
    Error("Blob port format is wrong :{}  {}", mqttOpt->sGuid, sp.back());
  }
  if (url == "open") {
    rc = BlobFlieMgr::Instance().open(ip, port, mqttOpt->sGuid, params);
  } else if (url == "close") {
    rc = BlobFlieMgr::Instance().close(params, ip);
  } else if (url.find("write") != string::npos) {
    rc = BlobFlieMgr::Instance().write(url, params, ip);
  } else if (url.find("config") != string::npos) {
    //
    nlohmann::json js;
    js = nlohmann::json::parse(params);
    if (js.contains("topicCount")) {
      m_topicCount = js["topicCount"].get<int>();
    }
    if (js.contains("maxThread")) {
      m_maxThread = js["maxThread"].get<int>();
    }
    if (js.contains("timeInterval")) {
      m_timeInterval = js["timeInterval"].get<int>();
    }
    //旧版本采用json格式，新版本采用pb格式
    if (js.contains("format")) {
      m_isNewVersion = js["format"].get<std::string>() == "pb";
      Info("nats data format = {} , isNewVersion = {}.", js["format"].get<std::string>(), m_isNewVersion);
    }
    if (js.contains("reserved")) {
      std::string reIDs = js["reserved"].get<std::string>();
      std::stringstream ss(reIDs);
      std::string item;
      while (std::getline(ss, item, ';')) {
        if (!item.empty()) m_setPrintId.emplace(item);
        Info("nats Print id = {}", item);
      }
    }
    Info("set nats parms:{} sucess.", params);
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
void NatsCenter::AppendSpot(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body,
                            int index) {
  // auto brdVal = valbd.add_spots();
  auto brdVal = m_vecVal[index].add_spots();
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

  auto now = std::chrono::system_clock::now();
  auto now_ms = std::chrono::time_point_cast<std::chrono::milliseconds>(now).time_since_epoch().count();

  for (const auto& spot : *body) {
    auto timestamp_ms = spot.collect_ms;
    if (timestamp_ms <= 0) {
      timestamp_ms = spot.time_ms;
    }
    if (timestamp_ms <= 0) {
      timestamp_ms = now_ms;
    }
    // auto sp = valbd.add_spots();
    auto sp = m_vecVal[index].add_spots();
    sp->set_resource_id(spot.resource_id);
    sp->set_data_timestamp_ms(spot.time_ms);

    if (spot.status == XbrotherStatus::Normal) {
      sp->set_val_is_nan(false);
      sp->set_timestamp(timestamp_ms / 1000);
      sp->set_timestamp_ms(timestamp_ms);
        if(3 == (0x03 & spot.reserve2)){
          sp->set_is_str(true);
          sp->set_str(spot.value);
      }else{
        try {
          sp->set_val(std::stod(spot.value));
          sp->set_is_str(false);
        } catch (const std::exception& e) {
          Debug("normal spot {} val {} catch {}", spot.resource_id, spot.value, e.what());
          sp->set_is_str(true);
          sp->set_str(spot.value);
        }
        }

    } else {
      if (spot.value.empty() || spot.value == "-") {
        sp->set_val_is_nan(true);
        sp->set_timestamp(timestamp_ms / 1000);
        sp->set_timestamp_ms(timestamp_ms);
      } else {
        Debug("nan spot {} val {}, timestamp_ms {}", spot.resource_id, spot.value, spot.time_ms);
        sp->set_val_is_nan(false);
        sp->set_timestamp(spot.time_ms / 1000);
        sp->set_timestamp_ms(spot.time_ms);
        if(3 == (0x03 & spot.reserve2)){
          sp->set_is_str(true);
          sp->set_str(spot.value);
        }else{
          try {
            sp->set_val(std::stod(spot.value));
            sp->set_is_str(false);
          } catch (const std::exception& e) {
            Debug("nan spot {} val {} catch {}", spot.resource_id, spot.value, e.what());
            sp->set_is_str(true);
            sp->set_str(spot.value);
          } catch (...) {
            Debug("nan spot {} val {} catch exp", spot.resource_id, spot.value);
            sp->set_is_str(true);
            sp->set_str(spot.value);
          }
        }
      }
    }
    sp->set_status(static_cast<ResourceStatus>(spot.status));
    sp->set_quality(spot.quality);
  }
}

std::string NatsCenter::Encode2PB() {
  auto buff = valbd.SerializeAsString();
  valbd.Clear();
  return buff;
}

}  // namespace xboard
}  // namespace xbrother
