#include "snmp_center.h"

#include "internal/pkg/util/valuetrans.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

using namespace util;

SnmpCenter::SnmpCenter() {
  m_runFlag = false;
  m_pl = nullptr;
  // m_valueQueue会在订阅消息队列时创建
  m_valueQueue = nullptr;
}

int SnmpCenter::InitNorth(INorthPlatform* pl) {
  if (pl != nullptr) {
    m_pl = pl;
  } else {
    return NOT_EXIST_ERROR;
  }
  //加载配置
  std::string cfgFilePath =
      "/home/xbrother/projects/au02/X86_DEBUG/xboard.v2/config/north_snmp.json";
  if (access(cfgFilePath.c_str(), F_OK) != 0) {
    cfgFilePath = "/home/xbrother/app/xboard.v2/config/north_snmp.json";
    if (access(cfgFilePath.c_str(), F_OK) != 0) {
      Error("snmp can not found config file: {}", cfgFilePath);
      return NOT_EXIST_ERROR;
    }
  }
  m_cfg = std::make_shared<SnmpConf>();
  xpack::json::decode_file(cfgFilePath, *m_cfg);
  //初始化mib管理器
  m_mibManager = std::make_shared<MibManager>();
  if (!m_mibManager->Init(m_cfg)) {
    Error("snmp init mib manager error");
    return CONFIG_ERROR;
  }
  //观察资源
  SharedResourceManager::GetInstance().Attach(m_mibManager);
  //初始化服务
  SnmpService::GetInstance().Init(
      [pl](const std::string& spot_id, const std::string& value) {
        return pl->Control(spot_id, value);
      },
      m_cfg);
  return SUCCESS_X;
}

//只会将状态改为启动
int SnmpCenter::StartOption(const XnorthOption& option) {
  if (m_runFlag) return SUCCESS_X;
  if (m_mibManager.use_count() > 0) {
    //不应该走这个分支
    m_mibManager->AsyncUpdate();
    Info("warring: the mibManager used is over due!");
  } else {
    //重新创建m_mibManager
    m_mibManager = std::make_shared<MibManager>();
    if (!m_mibManager->Init(m_cfg)) {
      Error("snmp init mib manager error");
      return CONFIG_ERROR;
    }
    //观察资源
    SharedResourceManager::GetInstance().Attach(m_mibManager);
    nlohmann::json optionJson;
    try {
      optionJson = nlohmann::json::parse(option.option());
      bool defaultOID = optionJson["oidRule"] == 1;

      if (!m_mibManager->UpdateOption(defaultOID, option.name())) {
        Error("snmp update resource error!");
        return TEMPLATE_NOT_FOUND;
      }
      m_mibManager->AsyncUpdate();
    } catch (const std::exception& e) {
      Error("parse snmp option error:{}", e.what());
      return PARAMS_ERROR;
    };
  }
  int ret = SnmpService::GetInstance().Start();
  if (ret != SUCCESS_X) {
    Error("snmp start server error");
    return ret;
  }
  ret = StartValueThread();
  if (SUCCESS_X != ret) {
    Error("snmp start start value thread error");
    return ret;
  }
  Info("snmp start success");
  return SUCCESS_X;
}

int SnmpCenter::UpdateOption(const XnorthOption& option) {
  Info("snmp update option:{}", option.DebugString());
  bool startFlag = option.enable();

  nlohmann::json optionJson;
  int ret;
  try {
    optionJson = nlohmann::json::parse(option.option());
    bool defaultOID = optionJson["oidRule"] == 1;
    bool needUpdate = m_mibManager->NeedUpdate(defaultOID);
    if (!m_mibManager->UpdateOption(defaultOID, option.name()))
      return TEMPLATE_NOT_FOUND;

    //只有当开启、需要更新时才全量更新
    if (startFlag && needUpdate) {
      m_mibManager->AsyncUpdate();
    }

    int port = optionJson["port"];
    std::string readCommunityKey = optionJson["readCommunityKey"];
    std::string writeCommunityKey = optionJson["writeCommunityKey"];
    //例如snmpV1，最后一位标志了版本
    auto version = option.protocol().back();
    if (version != '1' && version != '2') {
      Error("snmp north get not support version: {}", version);
      return NOT_SUPPORT_VERSION;
    }
    SnmpOption opt12(port, version, readCommunityKey.c_str(),
                     writeCommunityKey.c_str());

    needUpdate = SnmpService::GetInstance().UpdateOption(opt12);

    if (startFlag && needUpdate) {
      ret = SnmpService::GetInstance().Start();
      if (ret != SUCCESS_X) {
        Error("snmp create server error!");
        return ret;
      }
    }
  } catch (const std::exception& e) {
    Error("parse snmp option error:{}", e.what());
    return PARAMS_ERROR;
  };
  if (startFlag && !m_runFlag) {
    ret = StartValueThread();
    if (ret != SUCCESS_X) {
      Error("snmp start value thread error!");
      return ret;
    }
  }
  return SUCCESS_X;
}

int SnmpCenter::RefreshOption(const XnorthOption& option) {
  //// TODO在处理中心设置过期
  SharedResourceManager::GetInstance().SetOverDue();
  SharedResourceManager::GetInstance().UpdateResource("snmp_center");
  return SUCCESS_X;
}

int SnmpCenter::StopOption(const XnorthOption& option) {
  int ret = Stop();
  if (ret != SUCCESS_X) return ret;
  Info("stop snmp north success");
  return SUCCESS_X;
}

int SnmpCenter::GetOptionStatus(const XnorthOption& option,
                                std::string& status) {
  status = m_runFlag ? "SERVING" : "NOT_SERVING";
  return SUCCESS_X;
}

// as stop snmp service
int SnmpCenter::DeleteOption(const XnorthOption& option) {
  int ret = Stop();
  if (ret != SUCCESS_X) return ret;
  Info("delete snmp north success");
  return SUCCESS_X;
}

int SnmpCenter::FreeNorth() {
  int ret = Stop();
  if (ret != SUCCESS_X) return ret;
  Info("free snmp north success");
  return SUCCESS_X;
}

int SnmpCenter::AdvanceRPCNorth(const XnorthOption& option,
                                const std::string& url,
                                const std::string& params,
                                std::string& result) {
  if (!m_runFlag) return NOT_SUPPORT_ERROR;
  bool resFlag = false;
  if (url == "export") {
    result = params == "default" ? m_cfg->tableConf.defaultTablePath
                                 : m_cfg->tableConf.diyTablePath;
    //文件是否存在已在API层判断
    return SUCCESS_X;
  } else if (url == "import") {
    result = m_cfg->tableConf.tempTablePath;
    return SUCCESS_X;
  } else if (url == "load/check") {
    resFlag = LoadFile(result);
    if (!resFlag) return FORMAT_ERROR;

  } else if (url == "export:progress") {
    int ret;
    if (GetFileStatus(params, result, ret)) return ret;

    resFlag = GetCurrentMsg(params, result);
    if (!resFlag) return NOT_SUPPORT_OPERATION;

  } else if (url == "xnorth:progress") {
    resFlag = GetCurrentMsg("load", result);
    if (!resFlag) return NOT_SUPPORT_OPERATION;

  } else if (url == "device/deleted") {
    //删除设备，传入resource_id
    OnDeviceDeleted(params);
    return SUCCESS_X;
  } else if (url == "resource/post") {
    //添加和更新资源
    OnPostResource(params);
    return SUCCESS_X;
  }

  return resFlag ? SUCCESS_X : UNKNOW_ERROR;
}

int SnmpCenter::Stop() {
  // m_runFlag将在所有服务停止之后被置为false
  if (!m_runFlag) return SUCCESS_X;
  if (m_mibManager.use_count() < 1) return NOT_SUPPORT_OPERATION;

  m_mibManager->IgnoreResource();
  //先停止服务，防止资源已经释放了服务还在请求
  SnmpService::GetInstance().Stop();
  StopValueThread();
  //停止观察资源
  SharedResourceManager::GetInstance().Detach(m_mibManager);
  //直接准备析构掉mib
  m_mibManager.reset();
  return SUCCESS_X;
}

int SnmpCenter::StartValueThread() {
  //订阅spotvalue队列，之后会开始收到value
  int ret = m_pl->SubscribeValue(m_valueQueue);
  if (SUCCESS_X == ret) {
    m_runFlag = true;
    if (m_valueThread.joinable()) m_valueThread.join();
    std::thread thread_recv_value(&SnmpCenter::RecvSpotValue, this);
    m_valueThread.swap(thread_recv_value);
  }
  return ret;
}

void SnmpCenter::StopValueThread() {
  m_runFlag = false;
  m_pl->UnSubscribeValue(m_valueQueue);
  if (m_valueThread.joinable()) m_valueThread.join();
}

void SnmpCenter::RecvSpotValue() {
  Info("snmp start receive spot value...");

  if (m_mibManager->Empty()) {
    //等先拉设备信息
    m_mibManager->WaitResource();
    if (m_mibManager->Empty()) {
      //唤醒后仍然为空，表示m_mibManager被析构
      Error("no mib resource until snmp value thread exit!");
      return;
    }
  }

  bool hasValue = false;
#ifdef PUSHDIRECT
  //使用SpotValueWrapper直接解析,实际是走这里的
  std::shared_ptr<SpotValueWrapper> wrapper;
#else
  //没有进一步加工，可认为同PUSHDIRECT

  int spotSize = 0;
  std::string data;
  std::shared_ptr<SpotValue> boardInfo;
  std::shared_ptr<std::vector<SpotValue>> spotValues;
  PushValueReq request;
#endif

  while (m_runFlag) {
#ifdef PUSHDIRECT
    hasValue = m_valueQueue->Pop(wrapper);
    if (hasValue) {
      UpdateValue(wrapper->boardinfo, wrapper->spotvalues);
    }
#else
    hasValue = m_valueQueue->Pop(data);
    if (hasValue) {
      //解包队列数据，如果失败则直接丢弃数据
      if (!request.ParseFromString(data)) {
        Error("ParseFromString failed");
        continue;
      }
      //转成内部结构
      SpotValue_Proto2Agent(request.board(), boardInfo.get());
      spotSize = request.spots_size();
      spotValues->resize(spotSize);
      for (int i = 0; i < spotSize; ++i) {
        SpotValue_Proto2Agent(request.spots(i), &spotValues->at(i));
      }
      UpdateValue(boardInfo, spotValues);
    }
#endif
    else {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
    }
  }
  Info("snmp stop receive spot value, clear mib resource");
}

//交由MibManager更新测点值，boardInfo暂时没有使用到
void SnmpCenter::UpdateValue(
    const std::shared_ptr<SpotValue>& boardInfo,
    const std::shared_ptr<std::vector<SpotValue>>& spotValues) {
  return m_mibManager->ProcessSpotValue(spotValues);
}

bool SnmpCenter::LoadFile(std::string& resultMsg) {
  if (m_mibManager.use_count() > 0)
    return m_mibManager->CheckFileAndLoad(resultMsg);
  //生命周期结束
  resultMsg = "MIB管理已停止服务";
  return false;
}

//检查文件状态，true时不需要再调currentmsg
bool SnmpCenter::GetFileStatus(const std::string params, std::string& result,
                               int& statusCode) {
  if (m_mibManager.use_count() < 1) {
    Error("snmp try GetFileStatus but m_mibManager has been destroyed!");
    statusCode = NOT_SUPPORT_ERROR;
    return true;
  }
  if (params == "default") {
    if (!m_mibManager->CheckUpdateFile()) {
      ProgressMsg msg;
      msg.set_total(1);
      msg.set_current(1);
      msg.set_status(2);
      msg.set_msg("正在导出点表");
      result = msg.SerializeAsString();
      statusCode = SUCCESS_X;
      return true;
    }
  } else if (params == "diy") {
    ProgressMsg msg;
    msg.set_total(1);
    msg.set_current(1);

    if (MibFile::Exist(m_cfg->tableConf.diyTablePath)) {
      msg.set_status(2);
      msg.set_msg("正在导出点表");
    } else {
      msg.set_status(4);
      msg.set_msg("找不到文件，请先上传点表!");
    }
    statusCode = SUCCESS_X;
    result = msg.SerializeAsString();
    return true;
  } else {
    statusCode = TEMPLATE_NOT_FOUND;
    return true;
  }
  return false;
}

bool SnmpCenter::GetCurrentMsg(const std::string& id, std::string& res) {
  std::shared_ptr<CBlockQueue<ProgressMsg>> ptrQueue;
  if (!MsgManager<ProgressMsg>::GetInstance().GetQueue(id, ptrQueue))
    return false;  //获取进度队列超时，则考虑出错
  while (ptrQueue->Size() > 1) {
    ptrQueue->Pop();
  }
  ProgressMsg msg;
  if (!ptrQueue->Pop(msg)) {
    // pop超时，还在生产进度
    msg.set_status(3);
  } else {
    if (msg.total() == msg.current())
      MsgManager<ProgressMsg>::GetInstance().Remove(id);
  }
  res = msg.SerializeAsString();
  return true;
}

void SnmpCenter::OnDeviceDeleted(const std::string& params) {
  // TODO在处理中心设置过期
  SharedResourceManager::GetInstance().SetOverDue();
  if (m_mibManager.use_count() < 1) {
    Error("snmp try deal DeviceDeleted but m_mibManager has been destroyed!");
    return;
  }
  m_mibManager->OnDeviceDeleted(params);
}

void SnmpCenter::OnPostResource(const std::string& params) {
  // TODO在处理中心设置过期
  SharedResourceManager::GetInstance().SetOverDue();
  if (m_mibManager.use_count() < 1) {
    Error("snmp try deal PostResource but m_mibManager has been destroyed!");
    return;
  }
  m_mibManager->OnPostResource(params);
}

}  // namespace xboard
}  // namespace xbrother