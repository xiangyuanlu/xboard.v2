#include "kuaiMqtt_center.h"

#include "nlohmann/json.hpp"
#include "north/common/blob_file_mgr.h"
#include "north/util/shell_util.h"
#include "strings/x_split.h"
namespace xbrother {
namespace xboard {
using internal::pkg::proto::north::Resource;
using internal::pkg::proto::north::ResourceBundle;
KuaiMqttCenter::KuaiMqttCenter() {
  // m_clientMgr = std::make_shared<MqttClientMgr>();
  logger = std::make_shared<DebugLogger>();
}
KuaiMqttCenter::~KuaiMqttCenter() { FreeNorth(); }

int KuaiMqttCenter::InitNorth(INorthPlatform* pl) {
  Info("{} begin", __FUNCTION__);
  if (pl != nullptr) {
    m_pl = pl;
  } else {
    return NORTH_CREATE_ERROR;
  }

  if (!InitSubSpotValue()) {
    return NORTH_CREATE_ERROR;
  }

  if (!InitSubEvent()) {
    return NORTH_CREATE_ERROR;
  }

  StartThreads();
  return SUCCESS_X;
}

int KuaiMqttCenter::FreeNorth() {
  Info("{} begin", __FUNCTION__);
  StopThreads();
  // m_clientMgr->ClearClient();
  return 0;
}

bool KuaiMqttCenter::InitSubSpotValue() {
  int ret = m_pl->SubscribeValue(m_valueQueue);
  if (ret != 0) {
    Error("SubscribeValue failed:{}", getErrMsg(ret));
    return false;
  }
  Info("InitSubSpotValue success");
  return true;
}

bool KuaiMqttCenter::InitSubEvent() {
  int ret = m_pl->SubscribeEvent(m_eventQueue);
  if (ret != 0) {
    Error("SubscribeEvent failed:{}", getErrMsg(ret));
    return false;
  }
  Info("InitSubEvent success");
  return true;
}

int KuaiMqttCenter::AddOption(const XnorthOption& option) {
  // Debug("AddOption option:{}", option.DebugString());
  // auto mqttOpt = TransterOption(option);
  // auto client = m_clientMgr->GetClient(mqttOpt);
  // if (client == nullptr) {
  //   if (m_clientMgr->AddClient(mqttOpt)) {
  //     Info("AddClient success, client id:{}", mqttOpt->sId);
  //     return SUCCESS_X;
  //   }
  // } else {
  //   Error("AddOption client already have, clientOption:{}", mqttOpt->ToString());
  // }
  return NORTH_ADD_ERROR;
}

int KuaiMqttCenter::UpdateOption(const XnorthOption& option) {
  Info("UpdateOption option:{}", option.DebugString());
  auto kuaiMqttOpt = TransterOption(option);
  if (kuaiMqttOpt == nullptr) return NORTH_REQUEST_ERROR;
}

int KuaiMqttCenter::DeleteOption(const XnorthOption& option) {
  Info("DeleteOption option:{}", option.DebugString());
  // auto mqttOpt = TransterOption(option);
  // if (mqttOpt == nullptr) return NORTH_REQUEST_ERROR;
  // auto client = m_clientMgr->GetClient(mqttOpt);
  // if (client != nullptr) {
  //   //删除北向需加锁，否则debuglog获取的指针指向对象可能已经被析构
  //   std::lock_guard<std::mutex> lock(m_mutex);
  //   if (m_clientMgr->DeClient(mqttOpt)) {
  //     Info("DeleteOption success, client id:{}", mqttOpt->sId);
  //     return SUCCESS_X;
  //   }
  // } else {
  //   Error("DeleteOption error, this client is not exist, clientOption:{}", mqttOpt->ToString());
  // }
  return NORTH_DEL_ERROR;
}

int KuaiMqttCenter::StartOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  // auto clientOpt = TransterOption(option);
  // if (clientOpt == nullptr) return 1;
  // auto client = m_clientMgr->GetClient(clientOpt);
  // if (client != nullptr) {
  //   return int(client->Connect());
  // } else {
  //   Error("{} failed, this client is not exist, addr:{}", __FUNCTION__,
  //   option.target()); return 1;
  // }
  return 0;
}

int KuaiMqttCenter::StopOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  // auto clientOpt = TransterOption(option);
  // if (clientOpt == nullptr) return 1;
  // auto client = m_clientMgr->GetClient(clientOpt);
  // if (client != nullptr) {
  //   return int(client->DisConnect());
  // } else {
  //   Error("{} failed, this client is not exist, addr:{}", __FUNCTION__,
  //   option.target()); return 1;
  // }
  return 0;
}

int KuaiMqttCenter::GetOptionStatus(const XnorthOption& option, std::string& status) {
  // Info("GetOptionStatus option:{}", option.DebugString());
  // auto mqttOpt = TransterOption(option);
  // Info("GetOptionStatus mqttOpt:{}", mqttOpt->ToString());
  // if (mqttOpt == nullptr) return 1;
  // auto client = m_clientMgr->GetClient(mqttOpt);
  // if (client == nullptr) {
  //   Error("GetOptionStatus error, client cannot find, clientOption:{}", mqttOpt->ToString());
  //   return NORTH_GET_STATUS_ERROR;
  // } else {
  //   status = client->GetConnectStatus();
  //   return SUCCESS_X;
  // }
  return -1;
}

int KuaiMqttCenter::RefreshOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  // auto mqttOpt = TransterOption(option);
  // if (mqttOpt == nullptr) return 1;
  // auto client = m_clientMgr->GetClient(mqttOpt);
  // if (client == nullptr) {
  //   Error("RefreshOption error, client cannot find, clientOption:{}", mqttOpt->ToString());
  //   return NORTH_REFRESH_ERROR;
  // } else {
  //   NotifyXwebPushResource(client.get());
  //   return SUCCESS_X;
  // }
}

int KuaiMqttCenter::Control(const std::string& spot_id, const std::string& value) {
  Info("{} spot_id:{} value:{}", __FUNCTION__, spot_id, value);
  return m_pl->Control(spot_id, value);
}

int KuaiMqttCenter::AdvancedExecutor(const std::string& request, std::string& response) {
  int ret = m_pl->AdvanceRPCSouth(request, response);
  Info("{} called,response: {}", __FUNCTION__, response);
  return ret;
}

int KuaiMqttCenter::EventConfir(const std::string& eventID, const std::string& type) {
  Info("{} eventID:{} type:{}", __FUNCTION__, eventID, type);
  return m_pl->EventConfir(eventID, type);
}

void KuaiMqttCenter::StartThreads() {
  Info("{}", __FUNCTION__);
  m_runResource = true;
  m_runSpotValue = true;
  m_runEvent = true;
  std::thread thread_recv_resource(&KuaiMqttCenter::RevcResource, this);
  thread_recv_resource.detach();
  std::thread thread_recv_spotvalue(&KuaiMqttCenter::RecvSpotValue, this);
  thread_recv_spotvalue.detach();
  std::thread thread_recv_event(&KuaiMqttCenter::RecvEvent, this);
  thread_recv_event.detach();
}

void KuaiMqttCenter::StopThreads() {
  Info("{}", __FUNCTION__);
  std::lock_guard<std::mutex> lock(m_mutex);
  m_runResource = false;
  m_runSpotValue = false;
  m_runEvent = false;
}

std::shared_ptr<KuaiMqttOption> KuaiMqttCenter::TransterOption(const XnorthOption& option) {
  if (option.guid().empty() || option.id().empty()) {
    Error("TransterOption error, guid or id is empty, option:{}", option.DebugString());
    return nullptr;
  }

  std::shared_ptr<KuaiMqttOption> mqttOption = std::make_shared<KuaiMqttOption>();

  mqttOption->sId = option.id();
  mqttOption->sGuid = option.guid();
  mqttOption->sName = option.name();
  mqttOption->iPushInterval = option.pushinterval();  //单位分钟

  nlohmann::json optionJson = nlohmann::json::parse(option.option());
  mqttOption->sIp = optionJson["ip"];
  mqttOption->port = optionJson["port"];
  mqttOption->alarmKeepAlive = optionJson["alarmKeepAlive"];
  mqttOption->sPassword = optionJson["password"];

  return mqttOption;
}

void KuaiMqttCenter::RevcResource() {
  Info("{} running", __FUNCTION__);
  // while (m_runResource) {
  //   std::string buf = "";
  //   int size = 0;
  //   int rc = m_xwebShm->Pop(buf, size);
  //   if (rc < 0) {
  //     Error("RevcResource pop fail");
  //     break;
  //   }

  //   if (rc != 0 && buf.find("@EOF") == string::npos) {
  //     Error("RevcResource data crc check error, rc:{}", rc);
  //     continue;
  //   }

  //   if (size > buf.size() || buf.size() == 0) {
  //     Error("RevcResource data size error, size:{}, buf size:{}", size, buf.size());
  //     continue;
  //   }

  //   string token;
  //   auto pos = buf.find("\r\n");
  //   if (pos != string::npos && pos > 0 && pos < 100) {
  //     token = buf.substr(0, pos);
  //   }

  //   string temStr = buf.substr(pos + 2, size - pos - 2);
  //   if (buf.find("@EOF") != string::npos) {
  //     //含结束符的数据包不做转换，直接push
  //     Error("RevcResource data end:{}", temStr.c_str());
  //     PushResource(temStr, temStr, token);
  //   } else {
  //     //资源resource ID根据上层KE版本转换
  //     std::string result;
  //     ResourceBundle resourceBundle;
  //     resourceBundle.ParseFromString(temStr);
  //     for (int i = 0; i < resourceBundle.resources_size(); i++) {
  //       if (resourceBundle.resources(i).parent_id() == "project_root") continue;
  //       nlohmann::json resJs;
  //       try {
  //         resJs = nlohmann::json::parse(resourceBundle.resources(i).attributes());
  //         resourceBundle.mutable_resources(i)->set_resource_id((std::string)(resourceBundle.resources(i).parent_id()) +
  //                                                              "_" + (std::string)resJs["map_ids"]);
  //       } catch (const std::exception& e) {
  //         Error("parse resource failed! err:{},rid:{}", e.what(), resourceBundle.resources(i).resource_id());
  //         continue;
  //       }
  //     }
  //     resourceBundle.SerializePartialToString(&result);
  //     PushResource(temStr, result, token);
  //   }

  //   buf.clear();
  //   buf.shrink_to_fit();
  // }
  // //关闭共享内存
  // m_xwebShm->Close();
  Info("==========>Stop RevcResource success");
}

void KuaiMqttCenter::RecvSpotValue() {
  std::this_thread::sleep_for(std::chrono::milliseconds(5000));  //等先拉设备信息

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
      // if (recvCount % 100 == 0 || recvCount == 1) {
      //   Debug("RecvSpotValue list size:{}, resource_id:{}, spotvalue size:{},
      //   recvCount:{}", listsize, wrapper->boardinfo->resource_id,
      //         wrapper->spotvalues->size(), recvCount);
      //   Debug("==>boardinfo, resource_id:{}, value:{}, status:{},
      //   timestamp:{}", wrapper->boardinfo->resource_id,
      //   wrapper->boardinfo->value,
      //         wrapper->boardinfo->status, wrapper->boardinfo->timestamp);
      //   for (int i = 0; i < wrapper->spotvalues->size(); i++) {
      //     Debug("==>spotvalues id:{}, resource_id:{}, value:{}, status:{},
      //     timestamp:{}", i, (*wrapper->spotvalues)[i].resource_id,
      //           (*wrapper->spotvalues)[i].value,
      //           (*wrapper->spotvalues)[i].status,
      //           (*wrapper->spotvalues)[i].timestamp);
      //   }
      // }
      /*Info("-------pop nort vaule start--------{}",
           wrapper->spotvalues->size());
      for (int i = 0; i < wrapper->spotvalues->size(); i++) {
        Info("spot:{}--{}", wrapper->spotvalues->at(i).resource_id,
             wrapper->spotvalues->at(i).value);
      }
      Info("-------pop nort vaule end--------");*/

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
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  }
  //退订
  m_pl->UnSubscribeValue(m_valueQueue);

  Info("==========>Stop RecvSpotValue success");
}

void KuaiMqttCenter::RecvEvent() {
  std::this_thread::sleep_for(std::chrono::milliseconds(5000));  //等先拉设备信息

  Info("{} running", __FUNCTION__);
  bool hasValue = false;
  int recvCount = 0;
  int listsize = 0;
#ifdef PUSHDIRECT
  std::shared_ptr<EventInfo> wrapper;
#else
  int size = 0;
  std::string data;
  PushValueReq request;
#endif

  while (m_runEvent) {
#ifdef PUSHDIRECT
    hasValue = m_eventQueue->PopEvent(wrapper);
    listsize = m_eventQueue->EventSize();
#else
    hasValue = m_eventQueue->PopEvent(data);
#endif

    if (hasValue) {
      recvCount++;

#ifdef PUSHDIRECT
      PushEvent(wrapper);
#else
      // PushValue(boardInfo, spotValues);
#endif
    }

    if (!hasValue) {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
  }
  //退订
  m_pl->UnSubscribeEvent(m_eventQueue);

  Info("==========>Stop RecvEvent success");
}

void KuaiMqttCenter::PushResource(const std::string& resource, const std::string& resource_transform,
                                  const std::string& id) {
  // Debug("PushResource, id:{},resource:{}", id, resource);
  // if (id.empty()) {
  //   std::lock_guard<std::mutex> lock(m_mutex);
  //   for (auto client : m_clientMgr->GetAllClient()) {
  //     if (client.second->IsNewVersionKE())
  //       client.second->PushResource(resource);
  //     else
  //       client.second->PushResource(resource_transform);
  //   }
  // } else {
  //   auto client = m_clientMgr->GetClient(id);
  //   if (client != nullptr) {
  //     if (client->IsNewVersionKE())
  //       client->PushResource(resource);
  //     else
  //       client->PushResource(resource_transform);
  //   } else {
  //     Error("{} unknow client id:{}", __FUNCTION__, id);
  //   }
  // }
}

void KuaiMqttCenter::PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body) {
  // std::lock_guard<std::mutex> lock(m_mutex);
  // for (auto client : m_clientMgr->GetAllClient()) {
  //   auto hSourceCopy = std::make_shared<SpotValue>(*header);
  //   auto bSourceCopy = std::make_shared<std::vector<SpotValue>>(*body);

  //   if (client.second->Preprocess(hSourceCopy, bSourceCopy)) {
  //     std::string data = NorthUtil::EncodeByProtobuf(hSourceCopy, bSourceCopy);
  //     client.second->PushValue(data);
  //     logger->LogPrint(client.first, header, body);
  //   }
  // }
}

void KuaiMqttCenter::PushEvent(std::shared_ptr<EventInfo> eventInfo) {
  // std::lock_guard<std::mutex> lock(m_mutex);
  // for (auto client : m_clientMgr->GetAllClient()) {
  //   auto eventPtr = std::make_shared<EventInfo>(*eventInfo);
  //   std::string data = NorthUtil::EncodeEventToPB(eventInfo);
  //   client.second->PushEvent(data);
  // }
}

void KuaiMqttCenter::NotifyXwebPushResource(KuaiMqttClient* mqttclient, bool needclear) {
  // Info("NotifyXwebPushResource id:{}", mqttclient->GetOption()->sId);
  // //目前http写死，后续改成宏定义
  // auto DoGetResource = [=]() {
  //   std::string clientId = "";
  //   if (mqttclient != nullptr) {
  //     clientId = mqttclient->GetOption()->sId;
  //     if (needclear) {
  //       mqttclient->ClearResource();
  //     }
  //   }

  //   Info("DoGetResource client id:{}", clientId);
  //   nlohmann::json objReq;
  //   objReq["version"] = 0;
  //   objReq["type"] = "async";
  //   objReq["token"] = clientId;

  //   //这里目前也是写死，原来的xnorth是配置化
  //   // httpClient client("127.0.0.1", 80, 10000);
  //   // handy::HttpRequest& req = client.GetRequest();

  //   // req.body = objReqStr;
  //   Info("DoGetResource req={}", objReq.dump());
  //   // auto& resp = client.POST("/xcmdb.Cmdb/ListGetLocalResources", req);
  //   auto cli = cinatra::client_factory::instance().new_client();
  //   std::string url = "http://127.0.0.1:80/xcmdb.Cmdb/ListGetLocalResources";
  //   cinatra::response_data resp = cli->post(url, objReq.dump());

  //   if (resp.status != 200) {
  //     Error("client.POST failed, status:{}", resp.status);
  //   } else {
  //     std::string content = resp.resp_body.data();
  //     Info("DoGetResource recv={}", content.c_str());
  //   }
  //   cli->close();
  // };
  // thread t(DoGetResource);
  // t.detach();
}
int KuaiMqttCenter::AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                                    std::string& result) {
  // Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto mqttOpt = TransterOption(option);
  if (mqttOpt == nullptr) return 1;

  int rc = 0;
  if (url == "open") {
    rc = BlobFlieMgr::Instance().open(mqttOpt->sIp, mqttOpt->port, mqttOpt->sGuid, params);
  } else if (url == "close") {
    rc = BlobFlieMgr::Instance().close(params, mqttOpt->sIp);
  } else if (url.find("write") != string::npos) {
    rc = BlobFlieMgr::Instance().write(url, params, mqttOpt->sIp);
  }

  return rc;
}
int KuaiMqttCenter::DebugConnectionNorth(std::string& params) {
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