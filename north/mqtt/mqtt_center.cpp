#include "mqtt_center.h"

namespace xbrother {
namespace xboard {

MqttCenter::MqttCenter() { m_clientMgr = std::make_shared<MqttClientMgr>(); }
MqttCenter::~MqttCenter() {
  std::cout << "~MqttCenter()" << std::endl;
  FreeNorth();
}

int MqttCenter::InitNorth(INorthPlatform* pl) {
  std::cout << "MqttCenter::InitNorth" << std::endl;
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

  StartThreads();
  return SUCCESS_X;
}

int MqttCenter::FreeNorth() {
  Info("{} begin", __FUNCTION__);
  StopThreads();
  for (auto client : m_clientMgr->GetAllClient()) {
    client.second->Stop();
  }
  return 0;
}

bool MqttCenter::InitShm() {
  //目前写死，原来的xnorth是配置化
  std::cout << "MqttCenter::InitShm" << std::endl;
  m_xwebShm = GetShm("xweb-xnorth");
  m_xwebShm->SetOption("/dev/shm/", 1, SHM_BUF_DEFAULT_SIZE);
  if (m_xwebShm->Open() < 0) {
    Error("initShm open xweb fail");
    std::cout << "initShm open xweb fail" << std::endl;
    return false;
  }
  m_xwebShm->SetListenPort(101);
  Info("InitShm success");
  std::cout << "MqttCenter::InitShm success" << std::endl;
  return true;
}

bool MqttCenter::InitSubSpotValue() {
  std::cout << "InitSubSpotValue" << std::endl;
  int ret = m_pl->SubscribeValue(m_valueQueue);
  if (ret != 0) {
    Error("SubscribeValue failed:{}", getErrMsg(ret));
    std::cout << "SubscribeValue failed:" << getErrMsg(ret) << std::endl;
    return false;
  }
  Info("InitSubSpotValue success");
  std::cout << "InitSubSpotValue success" << std::endl;
  return true;
}

int MqttCenter::AddOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  std::cout << "MqttCenter::AddOption" << std::endl;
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
      std::cout << "AddClient success" << std::endl;
      return 0;
    }
  } else {
    Error("{} client already have, guid:{}", __FUNCTION__, mqttOpt->sGuid);
  }
  return 1;
}

int MqttCenter::UpdateOption(const XnorthOption& option) {
  Info("UpdateOption option:{}", option.DebugString());
  std::cout << "UpdateOption option:" << option.DebugString() << std::endl;
  auto mqttOpt = TransterOption(option);
  if (mqttOpt == nullptr) return 1;
  auto client = m_clientMgr->GetClient(mqttOpt);
  if (client == nullptr) {
    return AddOption(option);
  } else {
    auto northOption = client->GetOption();
    if (northOption->sIp != mqttOpt->sIp || northOption->port != mqttOpt->port || northOption->sGuid != mqttOpt->sGuid) {
      DeleteOption(option);
      std::this_thread::sleep_for(std::chrono::milliseconds(2000));  //等连接注册
      return AddOption(option);
    }
    client->SetOption(mqttOpt);
    return 0;
  }
}

int MqttCenter::DeleteOption(const XnorthOption& option) {
  Info("DeleteOption option:{}", option.DebugString());
  std::cout << "DeleteOption begin:" << option.DebugString() << std::endl;
  auto mqttOpt = TransterOption(option);
  if (mqttOpt == nullptr) return 1;
  auto client = m_clientMgr->GetClient(mqttOpt);
  if (client != nullptr) {
    if (m_clientMgr->DeClient(mqttOpt)) {
      Info("DeleteOption success, guid:", option.DebugString());
      return 0;
    }
  } else {
    Error("{} error: this client is not exist, addr:{}", __FUNCTION__, option.target());
  }
  return 1;
}

int MqttCenter::StartOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto clientOpt = TransterOption(option);
  if (clientOpt == nullptr) return 1;
  auto client = m_clientMgr->GetClient(clientOpt);
  if (client != nullptr) {
    return int(client->Connect());
  } else {
    Error("{} failed, this client is not exist, addr:{}", __FUNCTION__, option.target());
    return 1;
  }
  return 0;
}

int MqttCenter::StopOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto clientOpt = TransterOption(option);
  if (clientOpt == nullptr) return 1;
  auto client = m_clientMgr->GetClient(clientOpt);
  if (client != nullptr) {
    return int(client->DisConnect());
  } else {
    Error("{} failed, this client is not exist, addr:{}", __FUNCTION__, option.target());
    return 1;
  }
  return 0;
}

int MqttCenter::GetOptionStatus(const XnorthOption& option, std::string& status) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto mqttOpt = TransterOption(option);
  if (mqttOpt == nullptr) return 1;
  auto client = m_clientMgr->GetClient(mqttOpt);
  if (client == nullptr) {
    Error("GetOptionStatus error, client cannot find, guid:{}", mqttOpt->sGuid);
    return 1;
  } else {
    status = client->GetConnectStatus();
    return 0;
  }
}

int MqttCenter::RefreshOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto mqttOpt = TransterOption(option);
  if (mqttOpt == nullptr) return 1;
  auto client = m_clientMgr->GetClient(mqttOpt);
  if (client == nullptr) {
    Error("RefreshOption error, client cannot find, guid:{}", mqttOpt->sGuid);
    return 1;
  } else {
    NotifyXwebPushResource(client.get());
    return 0;
  }
}

int MqttCenter::Control(const std::string& spot_id, const std::string& value) {
  std::cout << "MqttCenter::Control spot_id:" << spot_id << " value:" << value << std::endl;
  Info("{} spot_id:{} value:{}", __FUNCTION__, spot_id, value);
  return m_pl->Control(spot_id, value);
}

void MqttCenter::StartThreads() {
  Info("{}", __FUNCTION__);
  std::cout << "MqttCenter::StartThreads" << std::endl;
  m_runResource = true;
  m_runSpotValue = true;
  std::thread thread_recv_resource(&MqttCenter::RevcResource, this);
  thread_recv_resource.detach();
  std::thread thread_recv_spotvalue(&MqttCenter::RecvSpotValue, this);
  thread_recv_spotvalue.detach();
}

void MqttCenter::StopThreads() {
  Info("{}", __FUNCTION__);
  std::cout << "MqttCenter::StopThreads" << std::endl;
  std::lock_guard<std::mutex> lock(m_mutex);
  m_runResource = false;
  m_runSpotValue = false;
}

std::shared_ptr<TNorthOption> MqttCenter::TransterOption(const XnorthOption& option) {
  if (option.guid() == "") {
    Error("TransterOption error, guid is empty");
    return nullptr;
  }

  std::shared_ptr<TNorthOption> mqttOption = std::make_shared<TNorthOption>();

  std::string target = option.target();
  if (target.find(":") == std::string::npos) {
    mqttOption->sIp = target;
    mqttOption->port = 6700;
  } else {
    size_t pos = target.find(":");
    // std::string ip = target.substr(0, pos);
    // std::string port = target.substr(pos + 1, target.length());

    mqttOption->sIp = target.substr(0, pos);
    mqttOption->port = std::atoi(target.substr(pos + 1, target.length()).c_str());
    Info("ip:{}, port:{}", mqttOption->sIp, mqttOption->port);
  }
  mqttOption->sGuid = option.guid();
  mqttOption->sName = option.name();
  mqttOption->needBreakCache = option.breakpoint();
  mqttOption->needTimingPush = option.timingpush();
  mqttOption->dMaxCache = option.continuetime();      //单位天
  mqttOption->iPushInterval = option.pushinterval();  //单位分钟
  std::cout << "option desc:" << mqttOption->ToString() << std::endl;
  Info("clientOption:{}", mqttOption->ToString());
  return mqttOption;
}

void MqttCenter::RevcResource() {
  std::cout << "MqttCenter::RevcResource begin" << std::endl;
  // return;
  if (m_xwebShm == nullptr) {
    Error("{} run fail", __FUNCTION__);
    std::cout << "MqttCenter::m_xwebShm is null" << std::endl;
    return;
  }
  Info("{} running", __FUNCTION__);
  while (m_runResource) {
    std::string buf = "";
    int size = 0;
    int rc = m_xwebShm->Pop(buf, size);
    if (rc < 0) {
      Error("{} pop fail", __FUNCTION__);
      std::cout << "=========pop fail" << std::endl;
      break;
    }

    if (rc != 0 && buf.find("@EOF") == string::npos) {
      Error("RevcResource data crc check error");
      std::cout << "=========data crc check Error" << std::endl;
      continue;
    }

    if (size > buf.size() || buf.size() == 0) {
      Error("RevcResource data size error");
      std::cout << "=========data size Error" << std::endl;
      continue;
    }

    string token;
    auto pos = buf.find("\r\n");
    if (pos != string::npos && pos > 0 && pos < 100) {
      token = buf.substr(0, pos);
    }

    string temStr = buf.substr(pos + 2, size - pos - 2);
    if (temStr.size() < 10) {
      Error("RevcResource data end:{}", temStr.c_str());
    }

    PushResource(temStr, token);

    buf.clear();
    buf.shrink_to_fit();
  }
  std::cout << "MqttCenter::RevcResource end" << std::endl;
}

void MqttCenter::RecvSpotValue() {
  std::this_thread::sleep_for(std::chrono::milliseconds(5000));  //等先拉设备信息
  // m_pl->SubscribeValue(m_valueQueue);
  std::cout << "===========MqttCenter::RecvSpotValue begin" << std::endl;

  Info("{} running", __FUNCTION__);
  bool hasValue = false;
  int recvCount = 0;
  int listsize = 0;
#ifdef PUSHDIRECT
  // uintptr_t bvPtr;
  // uintptr_t svsPtr;
  // std::string protobufData;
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
    // m_muResource.lock();
    hasValue = m_valueQueue->Pop(wrapper);
    listsize = m_valueQueue->Size();
    // m_muResource.unlock();
    // std::cout << "======hasValue1:" << hasValue << std::endl;
#else
    std::cout << "======hasValue2:" << hasValue << std::endl;
    hasValue = m_valueQueue->Pop(data);
#endif

    if (hasValue) {
      recvCount++;
#ifndef PUSHDIRECT
      //解包队列数据，如果失败丢弃数据
      if (!request.ParseFromString(data)) {
        // Error("ParseFromString failed");
        std::cout << "ParseFromString failed" << std::endl;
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
      if (recvCount % 100 == 0) {
        std::cout << "============================list size:" << listsize << std::endl;
        std::cout << "PushValue2 body size:" << wrapper->spotvalues->size() << " resource_id:" << wrapper->boardinfo->resource_id << std::endl;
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
      // std::cout << "===============no value" << std::endl;
    }
    // std::this_thread::sleep_for(std::chrono::milliseconds(2000));
  }
  //退订
  m_pl->UnSubscribeValue(m_valueQueue);
}

void MqttCenter::PushResource(const std::string& resource, const std::string& guid) {
  std::cout << "MqttCenter::PushResource，guid:" << guid << std::endl;
  Info("PushResource, guid:{}", guid);
  if (guid.empty()) {
    for (auto client : m_clientMgr->GetAllClient()) {
      client.second->PushResource(resource);
    }
  } else {
    if (m_clientMgr->GetAllClient().find(guid) != m_clientMgr->GetAllClient().end()) {
      m_clientMgr->GetAllClient()[guid]->PushResource(resource);
    } else {
      Error("{} unknow guid:{}", __FUNCTION__, guid);
    }
  }
}

void MqttCenter::PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body) {
  std::string data = NorthUtil::EncodeByProtobuf(header, body);
  for (auto client : m_clientMgr->GetAllClient()) {
    if (body->size() > 0) {
      client.second->PushValue(data, (*body)[0].resource_id, (*body)[0].status, header->timestamp);
      // client.second->PushValue(data, header, body);
    }
  }
}

void MqttCenter::NotifyXwebPushResource(MqttClient* mqttclient, bool needclear) {
  Info("NotifyXwebPushResource guid:{}", mqttclient->GetOption()->sGuid);
  //目前http写死，后续改成宏定义
  auto DoGetResource = [=]() {
    std::string clientGuid = "";
    if (mqttclient != nullptr) {
      clientGuid = mqttclient->GetOption()->sGuid;
      if (needclear) {
        mqttclient->ClearResource();
      }
    }

    Info("DoGetResource client guid:{}", clientGuid);

    rapidjson::Document objReq;
    objReq.SetObject();
    rapidjson::Document::AllocatorType& allocator = objReq.GetAllocator();
    objReq.AddMember("version", 0, allocator);
    objReq.AddMember("type", "async", allocator);

    rapidjson::Value real_value(rapidjson::kStringType);
    real_value.SetString(clientGuid.c_str(), clientGuid.size());
    objReq.AddMember("token", real_value, allocator);

    rapidjson::StringBuffer sb;
    rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(sb);
    objReq.Accept(writer);
    std::string objReqStr = sb.GetString();

    //这里目前也是写死，原来的xnorth是配置化
    httpClient client("127.0.0.1", 80, 10000);
    handy::HttpRequest& req = client.GetRequest();

    req.body = objReqStr;
    Info("DoGetResource req={}", objReqStr.c_str());
    auto& resp = client.POST("/xcmdb.Cmdb/ListGetLocalResources", req);
    if (resp.status != 200) {
      Error("client.POST failed, status:{}", resp.status);
    } else {
      std::string content = resp.body;
      Info("DoGetResource recv={}", content.c_str());
      std::cout << "===============>recv:" << content.c_str() << std::endl;
    }
  };
  thread t(DoGetResource);
  t.detach();
}

}  // namespace xboard
}  // namespace xbrother