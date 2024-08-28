#include "mqtt_center.h"

#include "nlohmann/json.hpp"
#include "north/common/blob_file_mgr.h"
#include "north/util/shell_util.h"
#include "strings/x_split.h"
namespace xbrother {
namespace xboard {
using internal::pkg::proto::north::Resource;
using internal::pkg::proto::north::ResourceBundle;
MqttCenter::MqttCenter() {
  m_clientMgr = std::make_shared<MqttClientMgr>();
  logger = std::make_shared<DebugLogger>();
}
MqttCenter::~MqttCenter() { FreeNorth(); }

int MqttCenter::InitNorth(INorthPlatform* pl) {
  Info("{} begin", __FUNCTION__);
  if (pl != nullptr) {
    m_pl = pl;
  } else {
    return NORTH_CREATE_ERROR;
  }

  if (!InitShm()) {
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

int MqttCenter::FreeNorth() {
  Info("{} begin", __FUNCTION__);
  StopThreads();
  m_clientMgr->ClearClient();
  return 0;
}

bool MqttCenter::InitShm() {
  //目前写死，原来的xnorth是配置化
  m_xwebShm = GetShm("xweb-xnorth");
  m_xwebShm->SetOption("/dev/shm/", 1, SHM_BUF_DEFAULT_SIZE);
  if (m_xwebShm->Open() < 0) {
    Error("InitShm open xweb fail");
    return false;
  }
  m_xwebShm->SetListenPort(101);
  Info("InitShm success");
  return true;
}

bool MqttCenter::InitSubSpotValue() {
  int ret = m_pl->SubscribeValue(m_valueQueue);
  if (ret != 0) {
    Error("SubscribeValue failed:{}", getErrMsg(ret));
    return false;
  }
  Info("InitSubSpotValue success");
  return true;
}

bool MqttCenter::InitSubEvent() {
  int ret = m_pl->SubscribeEvent(m_eventQueue);
  if (ret != 0) {
    Error("SubscribeEvent failed:{}", getErrMsg(ret));
    return false;
  }
  Info("InitSubEvent success");
  return true;
}

int MqttCenter::AddOption(const XnorthOption& option) {
  // Debug("AddOption option:{}", option.DebugString());
  auto mqttOpt = TransterOption(option);
  auto client = m_clientMgr->GetClient(mqttOpt);
  if (client == nullptr) {
    if (m_clientMgr->AddClient(mqttOpt)) {
      Info("AddClient success, client id:{}", mqttOpt->sId);
      pushSystemInfo(mqttOpt);
      return SUCCESS_X;
    }
  } else {
    Error("AddOption client already have, clientOption:{}", mqttOpt->ToString());
  }
  return NORTH_ADD_ERROR;
}

int MqttCenter::UpdateOption(const XnorthOption& option) {
  Info("UpdateOption option:{}", option.DebugString());
  auto mqttOpt = TransterOption(option);
  if (mqttOpt == nullptr) return NORTH_REQUEST_ERROR;

  //如果是断点续传 需要检查是否插了TF卡
  if (option.breakpoint() == 1) {
    if (!NorthUtil::CheckTF()) {
      if (System::GetMachineType() == "RBC02-PRO") {
        std::string cmd = " df  |grep home |awk  '{print $4}'";
        std::string usage = "";
        writeSystemCmdWithResultNoEndl(cmd, usage);
        try {
          int usageLeft = std::stoi(usage);
          if (usageLeft < 10485760) {
            Info("avaliable space less than 10 G ,avaliable space:{}", usageLeft);
            return NORTH_SPACE_NOT_ENOUGH;
          }  // left more than 10G,then use local space to save file

        } catch (const std::exception& e) {
          Error("error : {}", e.what());
          return NORTH_REQUEST_ERROR;
        }
      } else {
        return NORTH_UPD_NO_TF_CARD_ERROR;
      }
    }
  }
  //如果是断点续传 检查是否插了TF卡，但不返回错误
  if (option.breakpoint() == 2 && System::GetMachineType() == "RBC02-PRO") {
    if (!NorthUtil::CheckTF()) {
      Error("UpdateOption client:{} not TF card", option.id());
    }
  }

  auto client = m_clientMgr->GetClient(mqttOpt);
  if (client == nullptr) {
    return AddOption(option);
  } else {
    auto northOption = client->GetOption();
    if (northOption->sIp != mqttOpt->sIp || northOption->port != mqttOpt->port ||
        northOption->sGuid != mqttOpt->sGuid || northOption->isStandard != mqttOpt->isStandard) {
      DeleteOption(option);
      return AddOption(option);
    }
    client->SetOption(mqttOpt);
    pushSystemInfo(mqttOpt);
    return SUCCESS_X;
  }
}

int MqttCenter::DeleteOption(const XnorthOption& option) {
  Info("DeleteOption option:{}", option.DebugString());
  auto mqttOpt = TransterOption(option);
  if (mqttOpt == nullptr) return NORTH_REQUEST_ERROR;
  auto client = m_clientMgr->GetClient(mqttOpt);
  if (client != nullptr) {
    //删除北向需加锁，否则debuglog获取的指针指向对象可能已经被析构
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_clientMgr->DeClient(mqttOpt)) {
      Info("DeleteOption success, client id:{}", mqttOpt->sId);
      return SUCCESS_X;
    }
  } else {
    Error("DeleteOption error, this client is not exist, clientOption:{}", mqttOpt->ToString());
  }
  return NORTH_DEL_ERROR;
}

int MqttCenter::StartOption(const XnorthOption& option) {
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

int MqttCenter::StopOption(const XnorthOption& option) {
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

int MqttCenter::GetOptionStatus(const XnorthOption& option, std::string& status) {
  // Info("GetOptionStatus option:{}", option.DebugString());
  auto mqttOpt = TransterOption(option);
  Info("GetOptionStatus mqttOpt:{}", mqttOpt->ToString());
  if (mqttOpt == nullptr) return 1;
  auto client = m_clientMgr->GetClient(mqttOpt);
  if (client == nullptr) {
    Error("GetOptionStatus error, client cannot find, clientOption:{}", mqttOpt->ToString());
    return NORTH_GET_STATUS_ERROR;
  } else {
    status = client->GetConnectStatus();
    return SUCCESS_X;
  }
}

int MqttCenter::RefreshOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto mqttOpt = TransterOption(option);
  if (mqttOpt == nullptr) return 1;
  auto client = m_clientMgr->GetClient(mqttOpt);
  if (client == nullptr) {
    Error("RefreshOption error, client cannot find, clientOption:{}", mqttOpt->ToString());
    return NORTH_REFRESH_ERROR;
  } else {
    client->SetPushedDev(false);
    client->SetNotifyWebDev(true);
    client->SetNeedPushDev(true);
    NotifyXwebPushResource(client.get());
    return SUCCESS_X;
  }
}

int MqttCenter::Control(const std::string& spot_id, const std::string& value) {
  Info("{} spot_id:{} value:{}", __FUNCTION__, spot_id, value);
  return m_pl->Control(spot_id, value);
}

int MqttCenter::AdvancedExecutor(const std::string& request, std::string& response) {
  int ret = m_pl->AdvanceRPCSouth(request, response);
  Info("{} called,response: {}", __FUNCTION__, response);
  return ret;
}

int MqttCenter::EventConfir(const std::string& eventID, const std::string& type) {
  Info("{} eventID:{} type:{}", __FUNCTION__, eventID, type);
  return m_pl->EventConfir(eventID, type);
}

void MqttCenter::StartThreads() {
  Info("{}", __FUNCTION__);
  m_runResource = true;
  m_runSpotValue = true;
  m_runEvent = true;
  std::thread thread_recv_resource(&MqttCenter::RevcResource, this);
  thread_recv_resource.detach();
  std::thread thread_recv_spotvalue(&MqttCenter::RecvSpotValue, this);
  thread_recv_spotvalue.detach();
  std::thread thread_recv_event(&MqttCenter::RecvEvent, this);
  thread_recv_event.detach();
}

void MqttCenter::StopThreads() {
  Info("{}", __FUNCTION__);
  std::lock_guard<std::mutex> lock(m_mutex);
  m_runResource = false;
  m_runSpotValue = false;
  m_runEvent = false;
}

std::shared_ptr<TNorthOption> MqttCenter::TransterOption(const XnorthOption& option) {
  if (option.guid().empty() || option.id().empty()) {
    Error("TransterOption error, guid or id is empty, option:{}", option.DebugString());
    return nullptr;
  }

  std::shared_ptr<TNorthOption> mqttOption = std::make_shared<TNorthOption>();

  std::string target = option.target();
  if (target.find(":") == std::string::npos) {
    mqttOption->sIp = target;
    mqttOption->port = 6700;
    Debug("ip:{}, use default port:{}", mqttOption->sIp, mqttOption->port);
  } else {
    if (target.find_first_of(":") != target.find_last_of(":")) {
      if (auto p1 = target.find("["), p2 = target.find("]:");
          p1 != std::string::npos && p2 != std::string::npos && p2 - p1 > 2 && target.length() > p2 + 2) {
        // ipv6
        mqttOption->sIp = target.substr(p1 + 1, p2 - 1);
        mqttOption->port = std::atoi(target.substr(p2 + 2, target.length()).c_str());
        Debug("ip:{}, port:{}", mqttOption->sIp, mqttOption->port);
      } else {
        mqttOption->sIp = target;
        mqttOption->port = 6700;
        Debug("ip:{}, use default port:{}", mqttOption->sIp, mqttOption->port);
      }
    } else {
      // ipv4
      size_t pos = target.find(":");
      mqttOption->sIp = target.substr(0, pos);
      mqttOption->port = std::atoi(target.substr(pos + 1, target.length()).c_str());
      Debug("ip:{}, port:{}", mqttOption->sIp, mqttOption->port);
    }
  }
  mqttOption->sId = option.id();
  mqttOption->sGuid = option.guid();
  mqttOption->sName = option.name();
  mqttOption->needBreakCache = option.breakpoint() > 0 ? 1 : 0;
  mqttOption->needTimingPush = option.timingpush();
  mqttOption->dMaxCache = option.continuetime();      //单位天
  mqttOption->iPushInterval = option.pushinterval();  //单位分钟

  const auto& ref = option.GetReflection();
  const auto& des = option.GetDescriptor();
  const auto& field = des->FindFieldByName("isStandard");
  if (field != nullptr && !ref->HasField(option, field)) {
    // Error("{} isStandard does not set ,set defalut:true", option.id());
    mqttOption->isStandard = false;
  } else if (field != nullptr && ref->HasField(option, field)) {
    mqttOption->isStandard = option.isstandard();
  }

  // keepAlive
  try {
    nlohmann::json optionJson = nlohmann::json::parse(option.option());
    if (optionJson.contains("keepAlive")) {
      if (optionJson["keepAlive"].empty()) {
        Error("{} keepAlive does not set ,set defalut:10", option.id());
        mqttOption->keepAlive = 10;
      } else {
        mqttOption->keepAlive = optionJson["keepAlive"];
      }
    } else {
      mqttOption->keepAlive = 10;
      Info("north option does not contains keepAlive, option {}", option.option());
    }

    if (optionJson.contains("account")) {
      if (optionJson["account"].empty()) {
        Error("{} account does not set ,set defalut:"" ", option.id());
        mqttOption->account = "";
      } else {
        mqttOption->account = optionJson["account"];
      }
    } else {
      mqttOption->account = "";
      Info("north option does not contains account, option: {}", option.option());
    }
    if (optionJson.contains("pwd")) {
      if (optionJson["pwd"].empty()) {
        Error("{} pwd does not set ,set defalut:""  ", option.id());
        mqttOption->pwd = "";
      } else {
        mqttOption->pwd = optionJson["pwd"];
      }
    } else {
      mqttOption->pwd = "";
      Info("north option does not contains pwd, option: {}", option.option());
    }
    if (optionJson.contains("isJsonFormat")) {
      if (optionJson["isJsonFormat"].empty()) {
        Error(" {} isJsonFormat does not set ,set defalut:protobuf  ", option.id());
        mqttOption->isJsonFormat = "protobuf";
      } else {
        mqttOption->isJsonFormat = optionJson["isJsonFormat"];
      }
    } else {
      mqttOption->isJsonFormat = "protobuf";
      Info("north option does not contains isJsonFormat, option: {}", option.option());
    }
  } catch (const std::exception& e) {
    Info("parse north option json from db catch exption {}, option {}",
         e.what(), option.option());
  }

  // Info("clientOption:{}", mqttOption->ToString());
  return mqttOption;
}

void MqttCenter::RevcResource() {
  if (m_xwebShm == nullptr) {
    Error("{} run fail", __FUNCTION__);
    return;
  }
  Info("{} running", __FUNCTION__);
  int devNum = 0;
  while (m_runResource) {
    std::string buf = "";
    int size = 0;
    int rc = m_xwebShm->Pop(buf, size);
    if (rc < 0) {
      Error("RevcResource pop fail");
      break;
    }

    if (rc != 0 && buf.find("@EOF") == string::npos) {
      Error("RevcResource data crc check error, rc:{}", rc);
      continue;
    }

    if (size > buf.size() || buf.size() == 0) {
      Error("RevcResource data size error, size:{}, buf size:{}", size, buf.size());
      continue;
    }

    string token;
    auto pos = buf.find("\r\n");
    if (pos != string::npos && pos > 0 && pos < 100) {
      token = buf.substr(0, pos);
    }

    string temStr = buf.substr(pos + 2, size - pos - 2);
    Info(" ------ token={}, size={} ", token, size);
    Info(" ------ buf={}, temStr={} ", buf, temStr);

    for (auto client : m_clientMgr->GetAllClient()) {
      if (buf.find("@EOF") != string::npos) {
        //含结束符的数据包不做转换，直接push
        Error("RevcResource data end:{}, recv devices {}", temStr.c_str(),
              devNum);
        PushResource(temStr, temStr, client.second, token);
        devNum = 0;
      } else {
        //资源resource ID根据上层KE版本转换
        std::string result;
        ResourceBundle resourceBundle;
        resourceBundle.ParseFromString(temStr);
        Info(" ****** origin parsed resourceBundle={}", resourceBundle.DebugString());

        nlohmann::ordered_json jsData;
        auto res = nlohmann::ordered_json::array();

        auto mqttOpt = client.second->GetOption();
        if (mqttOpt->isJsonFormat == "protobuf") {
          Info(" 22222222, sGuid={}, isJsonFormat={} ", mqttOpt->sGuid, mqttOpt->isJsonFormat);
          for (int i = 0; i < resourceBundle.resources_size(); i++) {
            if (resourceBundle.resources(i).parent_id() == "project_root") {
              res[i]["resource_id"] =
                  resourceBundle.mutable_resources(i)->resource_id();
              res[i]["parent_id"] =
                  resourceBundle.mutable_resources(i)->parent_id();
              res[i]["version"] = resourceBundle.mutable_resources(i)->version();
              res[i]["deleted"] = resourceBundle.mutable_resources(i)->deleted();
              try {
                res[i]["attributes"] =
                    nlohmann::json::parse(resourceBundle.resources(i).attributes());
              } catch (const std::exception& e) {
                Error("json error {}", e.what());
              }
              continue;
            }

            nlohmann::json resJs;
            try {
              resJs = nlohmann::json::parse(resourceBundle.resources(i).attributes());
              resourceBundle.mutable_resources(i)->set_resource_id((std::string)(resourceBundle.resources(i).parent_id()) + "_" + (std::string)resJs["map_ids"]);
            } catch (const std::exception& e) {
              Error("parse resource failed! err:{},rid:{}", e.what(), resourceBundle.resources(i).resource_id());
              continue;
            }
          }
          resourceBundle.SerializePartialToString(&result);
          ++devNum;
          PushResource(temStr, result, client.second, token);

        } else if (mqttOpt->isJsonFormat == "json") {
          Info(" 33333333, sGuid={}, isJsonFormat={} ", mqttOpt->sGuid, mqttOpt->isJsonFormat);
          for (int i = 0; i < resourceBundle.resources_size(); i++) {
            if (resourceBundle.resources(i).parent_id() == "project_root") {
              res[i]["resource_id"] =
                  resourceBundle.mutable_resources(i)->resource_id();
              res[i]["parent_id"] =
                  resourceBundle.mutable_resources(i)->parent_id();
              res[i]["version"] = resourceBundle.mutable_resources(i)->version();
              res[i]["deleted"] = resourceBundle.mutable_resources(i)->deleted();
              try {
                res[i]["attributes"] =
                    nlohmann::json::parse(resourceBundle.resources(i).attributes());
              } catch (const std::exception& e) {
                Error("json error {}", e.what());
              }
              continue;
            }

            nlohmann::json attrJs;
            try {
              attrJs = nlohmann::json::parse(resourceBundle.resources(i).attributes());
              resourceBundle.mutable_resources(i)->set_resource_id((std::string)(resourceBundle.resources(i).parent_id()) + "_" + (std::string)attrJs["map_ids"]);
              res[i]["resource_id"] =
                  resourceBundle.mutable_resources(i)->resource_id();
              res[i]["parent_id"] =
                  resourceBundle.mutable_resources(i)->parent_id();
              res[i]["version"] = resourceBundle.mutable_resources(i)->version();
              res[i]["deleted"] = resourceBundle.mutable_resources(i)->deleted();
              res[i]["attributes"] = attrJs;
            } catch (const std::exception& e) {
              Error("parse resource failed! err:{},rid:{}", e.what(), resourceBundle.resources(i).resource_id());
              continue;
            }
          }
          jsData["resources"] = res;
          try {
            PushResource(temStr, jsData.dump(4), client.second, token);
            Info("old resourceBundle={}", temStr);
            Info("resourceBundle={}", jsData.dump(4));
          } catch (const std::exception& e) {
            Error("json error {}", e.what());
          }
        }
      }
    }
    buf.clear();
    buf.shrink_to_fit();
  }
  //关闭共享内存
  m_xwebShm->Close();
  Info("==========>Stop RevcResource success");
}

void MqttCenter::RecvSpotValue() {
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

void MqttCenter::RecvEvent() {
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

void MqttCenter::pushSystemInfo(std::shared_ptr<TNorthOption> mqttOpt) {
  Info(" ---{} begin ", __FUNCTION__);
  std::lock_guard<std::mutex> lock(m_mutex);
  std::string data;
  nlohmann::ordered_json sysInfoJson;
  if (mqttOpt->isJsonFormat == "json") {
    sysInfoJson["system_name"] = mqttOpt->sName;
    sysInfoJson["system_id"] = mqttOpt->sGuid;

    data = sysInfoJson.dump(4);
    Info(" SystemInfo data:{} ", data);

    auto client = m_clientMgr->GetClient(mqttOpt);
    if (client != nullptr) {
      client->PushSystemInfo(data);
    }
  }
}

void MqttCenter::PushResource(const std::string& resource, const std::string& resource_transform,
                              std::shared_ptr<MqttClient> cli, const std::string& id) {
  // if (id.empty()) {
  std::lock_guard<std::mutex> lock(m_mutex);
  // for (auto client : m_clientMgr->GetAllClient()) {
  if (cli->IsNewVersionKE())
    cli->PushResource(resource);
  else
    cli->PushResource(resource_transform);
  // }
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

void MqttCenter::PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body) {
  std::lock_guard<std::mutex> lock(m_mutex);
  for (auto client : m_clientMgr->GetAllClient()) {
    auto hSourceCopy = std::make_shared<SpotValue>(*header);
    auto bSourceCopy = std::make_shared<std::vector<SpotValue>>(*body);

    if (client.second->Preprocess(hSourceCopy, bSourceCopy)) {
      // todo
      std::string data;
      auto mqttOpt = client.second->GetOption();
      if (mqttOpt->isJsonFormat == "protobuf") {
        data = NorthUtil::EncodeByProtobuf(hSourceCopy, bSourceCopy);
      } else if(mqttOpt->isJsonFormat == "json"){
        data = NorthUtil::EncodeByJson(hSourceCopy, bSourceCopy);
      }
      client.second->PushValue(data);
      logger->LogPrint(client.first, header, body);
    }
  }
}

void MqttCenter::PushEvent(std::shared_ptr<EventInfo> eventInfo) {
  std::lock_guard<std::mutex> lock(m_mutex);
  for (auto client : m_clientMgr->GetAllClient()) {
    auto eventPtr = std::make_shared<EventInfo>(*eventInfo);
    std::string data = NorthUtil::EncodeEventToPB(eventInfo);
    client.second->PushEvent(data);
  }
}

void MqttCenter::NotifyXwebPushResource(MqttClient* mqttclient, bool needclear) {
  Info("NotifyXwebPushResource id:{}", mqttclient->GetOption()->sId);
  //目前http写死，后续改成宏定义
  auto DoGetResource = [=]() {
    std::string clientId = "";
    if (mqttclient != nullptr) {
      clientId = mqttclient->GetOption()->sId;
      if (needclear) {
        mqttclient->ClearResource();
      }
    }

    Info("DoGetResource client id:{}", clientId);
    nlohmann::json objReq;
    objReq["version"] = 0;
    objReq["type"] = "async";
    objReq["token"] = clientId;

    //这里目前也是写死，原来的xnorth是配置化
    // httpClient client("127.0.0.1", 80, 10000);
    // handy::HttpRequest& req = client.GetRequest();

    // req.body = objReqStr;
    Info("DoGetResource req={}", objReq.dump());
    // auto& resp = client.POST("/xcmdb.Cmdb/ListGetLocalResources", req);
    auto cli = cinatra::client_factory::instance().new_client();
    std::string url = "http://127.0.0.1:80/xcmdb.Cmdb/ListGetLocalResources";
    cinatra::response_data resp = cli->post(url, objReq.dump());

    if (resp.status != 200) {
      Error("client.POST failed, status:{}", resp.status);
    } else {
      std::string content = resp.resp_body.data();
      Info("DoGetResource recv={}", content.c_str());
    }
    cli->close();
  };
  thread t(DoGetResource);
  t.detach();
}
int MqttCenter::AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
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
int MqttCenter::DebugConnectionNorth(std::string& params) {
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