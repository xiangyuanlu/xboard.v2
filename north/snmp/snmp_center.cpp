#include "snmp_center.h"

#include "internal/pkg/util/valuetrans.h"
#include "mib_manager.h"
#include "pkg/error/error_code.h"
#include "pkg/util/msg_manager.h"
#include "snmp_file_manager.h"
#include "snmp_service.h"

namespace xbrother {
namespace xboard {

using namespace util;

SnmpCenter::SnmpCenter() {
  m_id = "";
  m_runFlag = false;
  m_pl = nullptr;
  // m_valueQueue会在订阅消息队列时创建
  m_valueQueue = nullptr;
  m_staticValueMap = std::make_shared<StaticValueMap>();
  m_cfg = std::make_shared<SnmpConf>();
  m_mibManager = std::make_shared<MibManager>();
}

int SnmpCenter::InitNorth(INorthPlatform* pl) {
  if (pl != nullptr) {
    m_pl = pl;
  } else {
    return NOT_EXIST_ERROR;
  }
  //加载配置
  std::string cfgFilePath =
#if defined(__x86_64)
      "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/SnmpNorth/"
      "config.json";
#else
      "/xbrother/app/xtemplate/norths/SnmpNorth/config.json";
#endif
  if (access(cfgFilePath.c_str(), F_OK) != 0) {
    Error("snmp can not found config file: {}", cfgFilePath);
    return CONFIG_ERROR;
  }
  //应用配置
  xpack::json::decode_file(cfgFilePath, *m_cfg);
  //初始化文件管理
  m_fileManager = std::make_shared<SnmpFileManager>();
  UpdateStaticValue("AU02-SNMP北向");
  //初始化mib管理器
  if (!m_mibManager->Init(m_cfg)) {
    Error("snmp init mib manager error");
    return CONFIG_ERROR;
  }
  //初始化服务
  SnmpService::GetInstance().Init(
      [pl](const std::string& spot_id, const std::string& value) {
        return pl->Control(spot_id, value);
      },
      m_cfg);
  return SUCCESS_X;
}

//只会将状态改为启动，不会更改配置
int SnmpCenter::StartOption(const XnorthOption& option) {
  Info("snmp start with option:{}", option.DebugString());
  if (m_runFlag) return SUCCESS_X;
  try {
    //检查一下默认资源表是否存在，防止停止服务时被后台删除
    nlohmann::json optionJson = nlohmann::json::parse(option.option());
    bool useDIYRule = optionJson["oidRule"] == -1;
    if (useDIYRule) {
      if (!m_fileManager->DIYFileAvailable()) {
        Error("snmp diyMetricFile: {} not found!",
              m_fileManager->GetDIYFilePath());
        return TEMPLATE_NOT_FOUND;
      }
    } else {
      UpdateStaticValue(option.name());
    }
  } catch (const std::exception& e) {
    Error("parse snmp option error:{}", e.what());
    return PARAMS_ERROR;
  };
  AddAsyncUpdateResourceTask(SNMP_START);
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
  Info("snmp update with option:{}", option.DebugString());

  if (m_id.empty()) {
    //初次/重新创建时，订阅资源变更消息
    resource::SHRCenter::GetInstance().Attach(m_mibManager);
  } else {
    if (option.id() != m_id) {
      Error("snmp north get conflicting id: {} , existing: {}", m_id,
            option.id());
      return NORTH_ALREAD_EXIST;
    }
  }

  bool startFlag = option.enable();
  int ret;
  try {
    nlohmann::json optionJson = nlohmann::json::parse(option.option());
    bool defaultOID = optionJson["oidRule"] == 1;
    if (defaultOID) {
      UpdateStaticValue(option.name());
    } else {
      //必须是页面手动上传过点表，或者点表已经生效过
      std::string submitName = optionJson["diyMetricMap"];
      if (submitName == "请先上传点表" || !m_fileManager->DIYFileAvailable()) {
        Error(
            "snmp diyMetricFile: {} not found or wasn't upload from the page!",
            m_fileManager->GetDIYFilePath());
        return TEMPLATE_NOT_FOUND;
      }
    }
    if (startFlag && m_mibManager->CheckUpdate(defaultOID)) {
      AddAsyncUpdateResourceTask(SNMP_UPDATE_ALL);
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
    if (SnmpService::GetInstance().UpdateOption(opt12) && startFlag) {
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
  m_id = option.id();
  return SUCCESS_X;
}

int SnmpCenter::RefreshOption(const XnorthOption& option) {
  //该接口一般由xweb发起，不好(不需要)界定返回错误码
  if (m_mibManager->Closed()) {
    OpDebug("snmp mibmanager has stopped, refresh not support");
    return NOT_SUPPORT_OPERATION;
  }
  AddAsyncUpdateResourceTask(SNMP_UPDATE_ALL);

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
  //停止观察资源
  resource::SHRCenter::GetInstance().Detach(m_mibManager);
  m_id.clear();
  if (ret != SUCCESS_X) return ret;
  Info("delete snmp north success");
  return SUCCESS_X;
}

int SnmpCenter::FreeNorth() {
  int ret = Stop();
  //停止观察资源
  resource::SHRCenter::GetInstance().Detach(m_mibManager);
  if (ret != SUCCESS_X) return ret;
  Info("free snmp north success");
  return SUCCESS_X;
}

int SnmpCenter::AdvanceRPCNorth(const XnorthOption& option,
                                const std::string& url,
                                const std::string& params,
                                std::string& result) {
  bool resFlag = false;
  if (url == "export") {
    //导出文件
    result = m_fileManager->GetExportFilePath(params);
    //文件是否存在已在API层判断
    return SUCCESS_X;
  } else if (url == "import") {
    //上传文件
    result = m_fileManager->GetImportFilePath();
    return SUCCESS_X;
  } else if (url == "check") {
    //校验文件
    resFlag = m_fileManager->CheckTempFile(result);
    if (!resFlag) return FORMAT_ERROR;

  } else if (url == "loadFile") {
    //检查并应用自定义点表
    nlohmann::json optionJson = nlohmann::json::parse(option.option());
    bool useDIYRule = optionJson["oidRule"] == -1;
    //若上传过新的文件，前端在提交文件名的值的时候会添加一个隐藏符号来标识更新过文件
    std::string submitName = optionJson["diyMetricMap"];
    if (m_fileManager->UpdateMetricMapName(submitName, m_cfg->fileConf.diyFile,
                                           useDIYRule)) {
      //无论上传的文件是否生效，都要把文件名改回应该显示的名字
      optionJson["diyMetricMap"] = m_fileManager->DIYFileProvided()
                                       ? m_cfg->fileConf.diyFile
                                       : "请先上传点表";
      XnorthOption northOption;
      northOption.CopyFrom(option);
      northOption.set_option(optionJson.dump());
      result = northOption.SerializeAsString();
      return SUCCESS_X;
    }
  } else if (url == "export:progress") {
    //导出文件进度
    int ret;
    if (FileAvailable(params, result, ret)) return ret;

    resFlag = GetCurrentMsg(params, result);
    if (!resFlag) return NOT_SUPPORT_OPERATION;

  } else if (url == "xnorth:progress") {
    //北向创建进度
    resFlag = GetCurrentMsg(params, result);
    if (!resFlag) return NOT_SUPPORT_OPERATION;
  }

  return resFlag ? SUCCESS_X : UNKNOW_ERROR;
}

bool SnmpCenter::UpdateResource(const std::string& flag, int totalStep) {
  std::shared_ptr<CBlockQueue<ProgressMsg>> ptrQueue;
  bool withMsg =
      (flag == SNMP_EXPORT || flag == SNMP_START) &&
      MsgManager<ProgressMsg>::GetInstance().GetQueue(flag, ptrQueue);
  ProgressMsg msg;
  if (withMsg) {
    msg.set_status(MsgStatus::Loading);
    msg.set_total(totalStep);
    msg.set_current(1);
    msg.set_msg("正在更新资源");
    ptrQueue->Push(msg);
  }

  if (!resource::SHRCenter::GetInstance().UpdateResource()) {
    //该分支不应该出现，但在xweb接口处理紧张时可能需要
    int retry = 0;
    while (retry < m_cfg->serviceConf.maxRepostNum ||
           m_cfg->serviceConf.maxRepostNum < 1) {
      retry++;
      if (withMsg) {
        char buffer[50];
        sprintf(buffer, "正在更新资源,重试次数 %d/%d", retry,
                m_cfg->serviceConf.maxRepostNum);
        msg.set_msg(buffer);
        ptrQueue->Push(msg);
      }

      std::this_thread::sleep_for(
          std::chrono::seconds(m_cfg->serviceConf.repostInterval));
      if (resource::SHRCenter::GetInstance().UpdateResource()) return true;
      Error("snmp update resource from cmdb error, retry {}/{}", retry,
            m_cfg->serviceConf.maxRepostNum);
    }
    //超过最大重试次数依然失败，日志和动画提示
    if (withMsg) {
      msg.set_status(MsgStatus::Disabled);
      msg.set_total(1);
      msg.set_current(1);
      msg.set_msg("更新失败!重启SNMP或可能会解决问题");
      ptrQueue->Push(msg);
      MsgManager<ProgressMsg>::GetInstance().Remove(flag, false);
    }

    Error(
        "snmp give up update resource after {} retry, you'd better restart it",
        retry);
    return false;
  }

  return true;
}

int SnmpCenter::Stop() {
  // m_runFlag将在所有服务停止之后被置为false
  if (!m_runFlag) return SUCCESS_X;
  //先停止服务，防止资源已经释放了服务还在请求
  SnmpService::GetInstance().Stop();

  m_mibManager->Flush();
  m_fileManager->StopExport();
  m_staticValueMap->Clear();
  if (m_resourceThread.joinable()) m_resourceThread.join();
  StopValueThread();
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

//更新静态资源，只有默认OID规则下从页面配置;当有更新时返回true
void SnmpCenter::UpdateStaticValue(const std::string& sValue) {
  const auto& sMap = m_staticValueMap->Content();
  auto sValueIt = sMap.find(SNMP_SYSTEM_NAME);
  //默认规则下，系统名称变化了就需要重新生成点表 TODO：只重新生成静态资源那一页
  if (sValueIt != sMap.end() && sValueIt->second.value != sValue) {
    m_fileManager->SetDefaultOverdue();
  }
  //防止从自定义点表中读到多余的点
  m_staticValueMap->Clear();
  StaticMibValue sMibValue;
  sMibValue.OID = m_cfg->staticOIDConf.systemName;
  sMibValue.value = sValue;
  m_staticValueMap->SetValue(SNMP_SYSTEM_NAME, sMibValue);
}

//添加异步全量测点值更新任务
//全量测点值更新和导出点表使用同一线程，防止系统过载
void SnmpCenter::AddAsyncUpdateResourceTask(const std::string& flag) {
  if (flag == SNMP_START) {
    auto msgQueue = MsgManager<ProgressMsg>::GetInstance().AddQueue(flag);
    ProgressMsg msg;
    msg.set_current(0);
    msg.set_total(1);
    msg.set_status(MsgStatus::Loading);
    msg.set_msg("正在准备更新");
    msgQueue->Push(msg);
  }
  if (m_resourceThread.joinable()) m_resourceThread.join();
  std::thread th(&MibManager::Update, m_mibManager.get(), flag);
  m_resourceThread.swap(th);
}

//添加异步导出默认资源表任务
//全量测点值更新和导出点表使用同一线程，防止系统过载
void SnmpCenter::AddAsyncExportTask() {
  auto msgQueue = MsgManager<ProgressMsg>::GetInstance().AddQueue(SNMP_EXPORT);
  ProgressMsg msg;
  msg.set_total(1);
  msg.set_current(0);
  msg.set_status(MsgStatus::Loading);
  msg.set_msg("等待更新文件");
  msgQueue->Push(msg);
  if (m_resourceThread.joinable()) m_resourceThread.join();
  std::thread th(&SnmpFileManager::UpdateDefaultFile, m_fileManager.get());
  m_resourceThread.swap(th);
}

//检查文件状态，true时不需要再调currentmsg
bool SnmpCenter::FileAvailable(const std::string params, std::string& result,
                               int& statusCode) {
  if (params == SNMP_EXPORT) {
    if (m_fileManager->DefaultFileAvailable()) {
      ProgressMsg msg;
      msg.set_total(1);
      msg.set_current(1);
      msg.set_status(2);
      msg.set_msg("正在导出点表");
      result = msg.SerializeAsString();
      statusCode = SUCCESS_X;
      return true;
    }
  } else if (params == SNMP_EXPORT_DIY) {
    ProgressMsg msg;
    msg.set_total(1);
    msg.set_current(1);

    if (m_fileManager->DIYFileAvailable()) {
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

}  // namespace xboard
}  // namespace xbrother