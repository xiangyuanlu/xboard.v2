#include "iec_61850_center.h"

#include <iostream>
#include <nlohmann/json.hpp>

#include "blob_file_mgr.h"

namespace xbrother {
namespace xboard {
IecCenter::IecCenter() {
  IecServer::GetInstance();
  m_pl = nullptr;
  m_runSpotValue = false;
}
IecCenter::~IecCenter() { FreeNorth(); }

int IecCenter::InitNorth(INorthPlatform* pl) {
  m_pl = pl;
  if (!InitSubSpotValue()) {
    return NORTH_CREATE_ERROR;
  }

  Info("InitNorth success");

  return SUCCESS_X;
}

bool IecCenter::InitSubSpotValue() {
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

void IecCenter::StartThreads() {
  Info("{}", __FUNCTION__);
  m_runSpotValue = true;
  std::thread thread_recv_spotvalue(&IecCenter::RecvSpotValue, this);
  thread_recv_spotvalue.detach();
}

void IecCenter::StopThreads() {
  Info("{}", __FUNCTION__);
  std::lock_guard<std::mutex> lock(m_mutex);
  m_runSpotValue = false;
}

int IecCenter::FreeNorth() {
  Info("{}", __FUNCTION__);
  StopThreads();
  IecServer::GetInstance().Stop();
  return 0;
}

void IecCenter::RecvSpotValue() {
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
      if (recvCount % 3000 == 0 || recvCount == 1) {
        Info(
            "==>RecvSpotValue list size:{}, resource_id:{}, spotvalue "
            "size:{}，recvCount:{}",
            listsize, wrapper->boardinfo->resource_id,
            wrapper->spotvalues->size(), recvCount);
      }

      PushValue(wrapper->boardinfo, wrapper->spotvalues);
#else
      PushValue(wrapper->boardinfo, wrapper->spotvalues);
#endif
    }

#ifdef PUSHDIRECT
    // if (boardInfo) delete boardInfo;
    // if (spotValues) delete spotValues;
#endif

    if (!hasValue) {
      std::this_thread::sleep_for(std::chrono::milliseconds(500));
    }
  }
  //退订
  m_pl->UnSubscribeValue(m_valueQueue);
}

int IecCenter::Control(const std::string& spot_id, const std::string& value) {
  Info("{} spot_id:{} value:{}", __FUNCTION__, spot_id, value);
  return m_pl->Control(spot_id, value);
}
void IecCenter::PushValue(std::shared_ptr<SpotValue> header,
                          std::shared_ptr<std::vector<SpotValue>> body) {
  auto s_list = std::list<SpotValue>();
  for (uint i = 0; i < body->size(); i++) {
    s_list.emplace_back(body->at(i));
  }
  s_list.emplace_back(SpotValue(header->id, header->resource_id, header->value,
                                header->status, header->timestamp));
  IecServer::GetInstance().PushValue(s_list);
}

std::shared_ptr<TNorthOption> IecCenter::TransterOption(
    const XnorthOption& option) {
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

int IecCenter::AddOption(const XnorthOption& option) { return 1; }

int IecCenter::UpdateOption(const XnorthOption& option) {
  int res = 0;
  Info("IEC61850 update option:{}", option.DebugString());
  nlohmann::json optionJson;
  int port = 102;
  std::string fileServicePath = "";
  try {
    optionJson = nlohmann::json::parse(option.option());
    port = optionJson["port"];
    fileServicePath = optionJson["filePath"];
  } catch (const std::exception& e) {
    Error("parse IEC61850 option error : {}", e.what());
    return PARAMS_ERROR;
  }
  int flag = 0;  // 0：不需要重启，如果是关闭的时候更新则把它开起来，1:需要重启，2：需要关闭
  //这里判断是否调用过高级接口上传配置文件，换了配置文件再保存需要重新读文件
  if (IecServer::GetInstance().getImportFlag())
    flag = 1;
  //修改过配置参数需要保存后重启，如果北向状态为关闭则保存关闭
  if (IecServer::GetInstance().getPort() != port || IecServer::GetInstance().getFileServicePath() != fileServicePath) {
    IecServer::GetInstance().setPort(port);
    IecServer::GetInstance().setFileServicePath(fileServicePath);
    flag = 1;
  }
  if (option.enable() == false) {
    flag = 2;
  }
  switch (flag) {
    case 0: {
      //检查收取数据线程是否运行
      if (!m_valueQueue) StartThreads();
      res = IecServer::GetInstance().Start();
      if (res != SUCCESS_X) {
        Info("iec61850 north start failed!");
        return res;
      }
      break;
    }
    case 1: {
      //检查收取数据线程是否运行
      if (!m_valueQueue) StartThreads();
      IecServer::GetInstance().Stop();
      res = IecServer::GetInstance().Start();
      if (res != SUCCESS_X) {
        Info("iec61850 north start failed!");
        return res;
      }
      break;
    }
    case 2: {
      IecServer::GetInstance().Stop();
      break;
    }

    default:
      break;
  }
  return SUCCESS_X;
}

int IecCenter::DeleteOption(const XnorthOption& option) {
  Info("delete IEC61850 north success");
  StopThreads();
  IecServer::GetInstance().Stop();
  return SUCCESS_X;
}

int IecCenter::StartOption(const XnorthOption& option) {
  Info("IEC61850 start option:{}", option.DebugString());
  nlohmann::json optionJson;
  int port = 102;
  std::string fileServicePath = "";
  try {
    optionJson = nlohmann::json::parse(option.option());
    port = optionJson["port"];
    fileServicePath = optionJson["filePath"];
  } catch (const std::exception& e) {
    Error("parse IEC61850 option error : {}", e.what());
    return PARAMS_ERROR;
  }
  //检查收取数据线程是否运行
  if (!m_valueQueue) StartThreads();

  IecServer::GetInstance().setPort(port);
  IecServer::GetInstance().setFileServicePath(fileServicePath);
  int ret = IecServer::GetInstance().Start();
  if (ret != SUCCESS_X) {
    Error("iec61850 server start failed!");
    StopThreads();
    return ret;
  }
  return SUCCESS_X;
}

int IecCenter::StopOption(const XnorthOption& option) {
  Info("IEC61850 start option:{}", option.DebugString());
  StopThreads();
  IecServer::GetInstance().Stop();
  return SUCCESS_X;
}
int IecCenter::AdvanceRPCNorth(const XnorthOption& option,
                               const std::string& url,
                               const std::string& params, std::string& result) {
  Info("{} option:{}", __FUNCTION__, option.DebugString());
  if (!IecServer::GetInstance().GetServerStatus()) return NOT_SUPPORT_ERROR;
  bool resFlag = true;
  if (url == "export") {
    result = params == "cfgModel"
                 ? IecServer::GetInstance().getCfgFilePath()
                 : IecServer::GetInstance().getDataMapFilePath();
    //文件是否存在已在API层判断
    return SUCCESS_X;
  } else if (url == "import") {
    result = params == "cfgModel"
                 ? IecServer::GetInstance().getCfgFilePath()
                 : IecServer::GetInstance().getDataMapFilePath();
    //有配置导入，标志位为true
    IecServer::GetInstance().setImportFlag(true);
    return SUCCESS_X;
  } else if (url == "load/check") {
    resFlag = IecServer::GetInstance().resourceManager->checkFile(result);
    if (!resFlag) return FORMAT_ERROR;

  } else if (url == "resource/post") {
    //添加和更新资源
    // OnPostResource(params);
    return SUCCESS_X;
  }

  return resFlag ? SUCCESS_X : UNKNOW_ERROR;
}
}  // namespace xboard
}  // namespace xbrother