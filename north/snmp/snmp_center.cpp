#include "snmp_center.h"

#include "internal/pkg/util/valuetrans.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
namespace xbrother {
namespace xboard {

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
      "/home/xbrother/projects/xboard.v2/X86_DEBUG/config/north_snmp.json";
  if (access(cfgFilePath.c_str(), F_OK) != 0) {
    cfgFilePath = "/home/xbrother/app/xboard.v2/config/north_snmp.json";
    if (access(cfgFilePath.c_str(), F_OK) != 0) return NOT_EXIST_ERROR;
  }
  SnmpConf cfg;
  xpack::json::decode_file(cfgFilePath, cfg);
  //初始化资源
  if (!MibManager::GetInstance()->Init(cfg.tableConf, cfg.argumentsConf,
                                       cfg.staticOIDConf.systemName)) {
    Error("snmp load resource error");
    // TODO：这里应该是resource error
    return NORTH_ADD_ERROR;
  }
  //初始化服务
  SnmpService::GetInstance().Init(
      [pl](const std::string& spot_id, const std::string& value) {
        return pl->Control(spot_id, value);
      },
      cfg.serviceConf.expiredTime, cfg.serviceConf.processThreadNum);
  return SUCCESS_X;
}

//只会将状态改为启动
int SnmpCenter::StartOption(const XnorthOption& option) {
  if (!MibManager::GetInstance()->Update()) {
    Error("snmp update resource error");
    return NORTH_REFRESH_ERROR;
  }
  if (!SnmpService::GetInstance().Start()) {
    Error("snmp start server error");
    return NORTH_REFRESH_ERROR;
  }
  int ret = StartValueThread();
  if (SUCCESS_X != ret) Error("snmp start start value thread error");
  Info("snmp start success");
  return ret;
}

int SnmpCenter::UpdateOption(const XnorthOption& option) {
  Info("snmp update option:{}", option.DebugString());
  bool startFlag = option.enable();
  rapidjson::Document optionJson;
  try {
    optionJson.Parse(option.option().c_str());
    bool defaultOID = optionJson["oidRule"].GetInt() == 1;
    bool needUpdate = MibManager::GetInstance()->NeedUpdate(defaultOID);
    if (!MibManager::GetInstance()->UpdateOption(defaultOID, option.name()))
      return NOT_SUPPORT_ERROR;

    //只有当开启、需要更新时才全量更新
    if (startFlag && needUpdate && !MibManager::GetInstance()->Update()) {
      Error("snmp update resource error! please restart snmp north");
      return NORTH_REFRESH_ERROR;
    }

    int port = optionJson["port"].GetInt();
    //例如snmpV1，最后一位标志了版本
    auto version = option.protocol().back();
    if (version != '1' && version != '2') return PARAMS_ERROR;
    SnmpOption opt12(port, version, optionJson["readCommunityKey"].GetString(),
                     optionJson["writeCommunityKey"].GetString());

    needUpdate = SnmpService::GetInstance().UpdateOption(opt12);

    if (startFlag && needUpdate && !SnmpService::GetInstance().Start()) {
      Error("snmp create server error!");
      return NORTH_CREATE_ERROR;
    }
  } catch (const std::exception& e) {
    Error("parse snmp option error:{}", e.what());
    return PARAMS_ERROR;
  };
  if (startFlag && StartValueThread() != SUCCESS_X) {
    Error("snmp start value thread error!");
    return NORTH_CREATE_ERROR;
  }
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
    resFlag = MibManager::GetInstance()->GetExportFilePath(params, result);
    if (!resFlag) return NOT_EXIST_ERROR;
  } else if (url == "import") {
    result = MibManager::GetInstance()->GetImportFilePath();
    return SUCCESS_X;
  } else if (url == "load/check") {
    resFlag = MibManager::GetInstance()->CheckFileAndLoad(result);
    if (!resFlag) return FORMAT_ERROR;

  } else if (url == "export:progress") {
    if (params == "default") {
      if (!MibManager::GetInstance()->CheckUpdateFile()) {
        ProgressMsg msg;
        msg.set_total(1);
        msg.set_current(1);
        msg.set_status(2);
        msg.set_msg("正在导出点表");
        result = msg.SerializeAsString();
        return SUCCESS_X;
      }
    } else if (params == "diy") {
      if (MibManager::GetInstance()->CheckExistFile("diy")) {
        ProgressMsg msg;
        msg.set_total(1);
        msg.set_current(1);
        msg.set_status(2);
        msg.set_msg("正在导出点表");
        result = msg.SerializeAsString();
        return SUCCESS_X;
      }
      return NOT_EXIST_ERROR;
    } else {
      return NOT_SUPPORT_ERROR;
    }

    resFlag = GetCurrentMsg(params, result);
    if (!resFlag) return NOT_SUPPORT_ERROR;

  } else if (url == "xnorth:progress") {
    resFlag = GetCurrentMsg("load", result);
    if (!resFlag) return NOT_SUPPORT_ERROR;

  } else if (url == "device/deleted") {
    //删除设备，传入resource_id
    MibManager::GetInstance()->OnDeviceDeleted(params);
    return SUCCESS_X;
  } else if (url == "resource/post") {
    //添加和更新资源
    MibManager::GetInstance()->OnPostResource(params);
    return SUCCESS_X;
  }

  return resFlag ? SUCCESS_X : UNKNOW_ERROR;
}

int SnmpCenter::Stop() {
  MibManager::GetInstance()->IgnoreResource();
  //先停止服务，防止资源已经释放了服务还在请求
  bool stopped = SnmpService::GetInstance().Stop();
  if (!stopped) {
    Error("snmp stop socket server error");
    return UNKNOW_ERROR;  //一般不会发生
  }
  StopValueThread();
  return SUCCESS_X;
}

int SnmpCenter::StartValueThread() {
  if (m_runFlag) return SUCCESS_X;
  //订阅spotvalue队列，之后会开始收到value
  int ret = m_pl->SubscribeValue(m_valueQueue);
  if (SUCCESS_X == ret) {
    m_runFlag = true;
    std::thread thread_recv_value(&SnmpCenter::RecvSpotValue, this);
    m_valueThread.swap(thread_recv_value);
  }
  return ret;
}

void SnmpCenter::StopValueThread() {
  m_runFlag = false;
  m_pl->UnSubscribeValue(m_valueQueue);
  m_valueThread.join();
}

void SnmpCenter::RecvSpotValue() {
  Info("snmp start receive spot value...");
  //等先拉设备信息
  std::this_thread::sleep_for(std::chrono::milliseconds(5000));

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
  //在此处释放而不是接口处，能够及时回收物理内存
  MibManager::GetInstance()->FreeResource();
}

//交由MibManager更新测点值，boardInfo暂时没有使用到
void SnmpCenter::UpdateValue(
    std::shared_ptr<SpotValue> boardInfo,
    std::shared_ptr<std::vector<SpotValue>> spotValues) {
  return MibManager::GetInstance()->ProcessSpotValue(spotValues);
}

bool SnmpCenter::GetCurrentMsg(const std::string& id, std::string& res) {
  std::shared_ptr<CBlockQueue<ProgressMsg>> ptrQueue;
  if (!MsgManager<ProgressMsg>::GetInstance().GetQueue(id, ptrQueue))
    return false;
  while (ptrQueue->Size() > 1) {
    ptrQueue->Pop();
  }
  ProgressMsg msg;
  if (!ptrQueue->Pop(msg)) {
    msg.set_status(3);
  } else {
    if (msg.total() == msg.current())
      MsgManager<ProgressMsg>::GetInstance().Remove(id);
  }

  res = msg.SerializeAsString();
  return true;
}

}  // namespace xboard
}  // namespace xbrother