#include "kuaiMqtt_center.h"

#include "nlohmann/json.hpp"
#include "north/common/blob_file_mgr.h"
#include "north/util/shell_util.h"
#include "pkg/error/error_code.h"
#include "pkg/util/uuid/sole.hpp"
#include "strings/x_split.h"
namespace xbrother {
namespace xboard {
using internal::pkg::proto::north::Resource;
using internal::pkg::proto::north::ResourceBundle;
KuaiMqttCenter::KuaiMqttCenter() {
  mqttClient = std::make_shared<KuaiMqttClient>();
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

  return SUCCESS_X;
}

int KuaiMqttCenter::FreeNorth() {
  Info("{} begin", __FUNCTION__);
  StopThreads();
  // TODO通知客户端关闭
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

void KuaiMqttCenter::CancelSubSpotValue() {
  if (m_pl != nullptr) {
    m_pl->UnSubscribeValue(m_valueQueue);
  }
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
  //不会被调用
  return NORTH_ADD_ERROR;
}

int KuaiMqttCenter::UpdateOption(const XnorthOption& option) {
  Info("UpdateOption option:{}", option.DebugString());
  auto kuaiMqttOpt = TransterOption(option);
  if (kuaiMqttOpt == nullptr) return NORTH_REQUEST_ERROR;
  int res = SUCCESS_X;

  //判断更新状态决定是否重启
  int flag = 0;  // 0：不需要重启，如果是关闭的时候更新则把它开起来，1:需要重启，2：需要关闭
  //这里判断是否调用过高级接口上传配置文件，换了配置文件再保存需要重新读文件
  if (mqttClient->getImportFlag()) flag = 1;
  //修改过配置参数需要保存后重启，如果北向状态为关闭则保存关闭
  auto clientOption = mqttClient->GetOption();
  if (clientOption == nullptr || !clientOption->Compare(*kuaiMqttOpt)) {
    flag = 1;
  }
  if (option.enable() == false) {
    flag = 2;
  }
  switch (flag) {
    case 0: {
      //检查收取数据线程是否运行
      if (!m_runSpotValue) {
        StartThreads();
      }
      mqttClient->SetOption(kuaiMqttOpt);
      mqttClient->Start();
      break;
    }
    case 1: {
      //检查收取数据线程是否运行
      if (!m_runSpotValue) {
        StartThreads();
      }
      if (mqttClient->GetStatus()) {
        mqttClient->Stop();
      }
      mqttClient->SetOption(kuaiMqttOpt);
      mqttClient->Start();
      return res;
    } break;
    case 2: {
      if (m_runSpotValue) {
        StopThreads();
      }
      mqttClient->Stop();
      mqttClient->SetOption(kuaiMqttOpt);
      break;
    }

    default:
      break;
  }
  return SUCCESS_X;
}

std::string KuaiMqttCenter::CheckOption(const XnorthOption& option) {
  nlohmann::json optionJson = nlohmann::json::parse(option.option());
  std::string clientid = optionJson["clientid"];
  bool flag = false;
  //传入空的client则自动生成一个
  if (clientid.empty() || clientid == "undefined") {
    sole::uuid uid = sole::uuid4();
    clientid = uid.str();
    clientid.erase(std::remove(clientid.begin(), clientid.end(), '-'), clientid.end());
    optionJson["clientid"] = clientid;
    flag = true;
  }

  std::string name = optionJson["usrname"];
  if (name == "undefined") {
    optionJson["usrname"] = "";
    flag = true;
  }

  std::string password = optionJson["password"];
  if (password == "undefined") {
    optionJson["password"] = "";
    flag = true;
  }

  if (flag) {
    XnorthOption northOption;
    northOption.CopyFrom(option);
    northOption.set_option(optionJson.dump());
    std::string result = northOption.SerializeAsString();
    return result;
  } else {
    return "";
  }
}
int KuaiMqttCenter::DeleteOption(const XnorthOption& option) {
  Info("DeleteOption option:{}", option.DebugString());
  StopThreads();
  mqttClient->Stop();
  return SUCCESS_X;
}

int KuaiMqttCenter::StartOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  auto kuaiMqttOpt = TransterOption(option);
  if (kuaiMqttOpt == nullptr) return NORTH_REQUEST_ERROR;
  mqttClient->SetOption(kuaiMqttOpt);
  mqttClient->Start();
  int res = SUCCESS_X;
  return 0;
}

int KuaiMqttCenter::StopOption(const XnorthOption& option) {
  Info("{} KuaiShou mqtt", __FUNCTION__);
  StopThreads();
  mqttClient->Stop();
  return SUCCESS_X;
}

int KuaiMqttCenter::GetOptionStatus(const XnorthOption& option, std::string& status) {
  return -1;
}

int KuaiMqttCenter::RefreshOption(const XnorthOption& option) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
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
  std::lock_guard<std::mutex> lock(m_mutex);
  m_runResource = true;
  m_runSpotValue = true;

  thread_recv_spotvalue = std::thread(&KuaiMqttCenter::RecvSpotValue, this);
}

void KuaiMqttCenter::StopThreads() {
  Info("{}", __FUNCTION__);
  std::lock_guard<std::mutex> lock(m_mutex);
  m_runResource = false;
  m_runSpotValue = false;
  if (thread_recv_spotvalue.joinable()) {
    thread_recv_spotvalue.join();
  }
}

std::shared_ptr<KuaiMqttOption> KuaiMqttCenter::TransterOption(const XnorthOption& option) {
  if (option.guid().empty() || option.id().empty()) {
    Error("TransterOption error, guid or id is empty, option:{}", option.DebugString());
    return nullptr;
  }

  std::shared_ptr<KuaiMqttOption> mqttOption = std::make_shared<KuaiMqttOption>();
  try {
    mqttOption->sId = option.id();

    mqttOption->iPushInterval = option.pushinterval();  //单位分钟

    nlohmann::json optionJson = nlohmann::json::parse(option.option());
    std::string str = optionJson.dump();
    std::cout << str << std::endl;
    mqttOption->sGuid = optionJson["clientid"];
    mqttOption->area = optionJson["area"];
    mqttOption->building = optionJson["building"];
    mqttOption->room = optionJson["room"];
    mqttOption->au02id = optionJson["au02id"];
    mqttOption->sIp = optionJson["ipaddr"];
    mqttOption->port = optionJson["port"];
    mqttOption->sName = optionJson["usrname"];
    mqttOption->sPassword = optionJson["password"];
    return mqttOption;
  } catch (const std::exception& e) {
    Error("KuaiShou north parse option error : {}", std::string(e.what()));
    return nullptr;
  }
}

void KuaiMqttCenter::RecvSpotValue() {
  Info("{} running", __FUNCTION__);
  bool hasValue = false;
  int listsize = 0;
#ifdef PUSHDIRECT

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

      PushValue(wrapper->boardinfo, wrapper->spotvalues);
#else
      PushValue(boardInfo, spotValues);
#endif
    }

    if (!hasValue) {
      std::this_thread::sleep_for(std::chrono::milliseconds(200));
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
  mqttClient->PushValue(header, body);
}

void KuaiMqttCenter::PushEvent(std::shared_ptr<EventInfo> eventInfo) {
  // std::lock_guard<std::mutex> lock(m_mutex);
  // for (auto client : m_clientMgr->GetAllClient()) {
  //   auto eventPtr = std::make_shared<EventInfo>(*eventInfo);
  //   std::string data = NorthUtil::EncodeEventToPB(eventInfo);
  //   client.second->PushEvent(data);
  // }
}

int KuaiMqttCenter::AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                                    std::string& result) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  bool resFlag = true;
  if (url == "export") {
    mqttClient->CheckResource();
    result = mqttClient->GetResourceFilePath();
    //文件是否存在会在API层判断
    return SUCCESS_X;
  } else if (url == "import") {
    result = mqttClient->GetTemResourceFilePath();

    return SUCCESS_X;
  } else if (url == "check") {
    if (params == "modelFile") {
      resFlag = mqttClient->CheckTemFile(result);
    }
    if (!resFlag)
      return FORMAT_ERROR;
    else {
      //配置导入成功，标志位为true
      // IecServer::GetInstance().setImportFlag(true);
      return SUCCESS_X;
    }

  } else if (url == "loadFile") {
    bool loadFlag = false;
    nlohmann::json optionJson;
    optionJson = nlohmann::json::parse(option.option());
    //若上传过新的文件，前端在提交文件名的值的时候会添加一个隐藏符号来标识更新过文件
    if (optionJson["resourceFile"] != "config.xlsx" && optionJson["resourceFile"] != "资源配置表") {
      optionJson["modelFile"] = "config.xlsx";
      mqttClient->MoveTemResourceFile();
      loadFlag = true;
    }
    if (loadFlag) {
      XnorthOption northOption;
      northOption.CopyFrom(option);
      northOption.set_option(optionJson.dump());
      result = northOption.SerializeAsString();
    }
    mqttClient->CleanTemFile();

    //检查更新option
    result = CheckOption(option);
    return SUCCESS_X;
  } else if (url == "resource/post") {
    //添加和更新资源
    // OnPostResource(params);
    return SUCCESS_X;
  } else if (url == "checkDirty") {
    //是否需要脏位更新option
    result = "true";  //实际不读，但不能为空，防止有的北向默认返回成功
    return SUCCESS_X;
  }

  return resFlag ? SUCCESS_X : UNKNOW_ERROR;
}
int KuaiMqttCenter::DebugConnectionNorth(std::string& params) {
  return 0;
}

}  // namespace xboard
}  // namespace xbrother