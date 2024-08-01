#include "modbus_center.h"

#include <unistd.h>

#include "internal/pkg/util/valuetrans.h"
#include "modbus_file_manager.h"
#include "modbus_service.h"
#include "modbusdef/modbus_define.h"
#include "pkg/error/error_code.h"
#include "pkg/util/msg_manager.h"
#include "reg_manager.h"
namespace xbrother {
namespace xboard {

using namespace util;

ModbusCenter::ModbusCenter() {
  m_runFlag = false;
  m_pl = nullptr;
  // m_valueQueue会在订阅消息队列时创建
  m_valueQueue = nullptr;
  m_cfg = std::make_unique<ModbusConf>();
  m_regManager = std::make_shared<RegManager>();
}

int ModbusCenter::InitNorth(INorthPlatform* pl) {
  if (pl != nullptr) {
    m_pl = pl;
  } else {
    return NOT_EXIST_ERROR;
  }
  // 加载配置
  std::string cfgFilePath =
#if defined(__x86_64)
      "/home/xbrother/projects/au02/X86_DEBUG/xtemplate/norths/ModbusTCPNorth/"
      "config.json";
#else
      "/xbrother/app/xtemplate/norths/ModbusTCPNorth/config.json";
#endif
  if (access(cfgFilePath.c_str(), F_OK) != 0) {
    Error("snmp can not found config file: {}", cfgFilePath);
    return CONFIG_ERROR;
  }
  //应用配置
  try {
    xpack::json::decode_file(cfgFilePath, *m_cfg);
  } catch (const std::exception& e) {
    Error("decode cfg json {} catch exception {}", cfgFilePath, e.what());
    return CONFIG_ERROR;
  }
  //初始化文件管理
  m_fileManager = std::make_unique<ModbusFileManager>();
  //初始化服务
  ModbusService::GetInstance().Init(
      [pl](const std::string& spot_id, const std::string& value) {
        return pl->Control(spot_id, value);
      });

  // 判断自定义点表是否存在
  if (m_cfg->fileConf.uploadDiyfile == "upload") {
    m_fileManager->SetUploadDiy();
  }

  return SUCCESS_X;
}

//只会将状态改为启动，不会更改配置
int ModbusCenter::StartOption(const XnorthOption& option) {
  Info("modbus start with option:{}", option.DebugString());
  if (m_runFlag.load()) return SUCCESS_X;
  std::lock_guard<std::mutex> lock(m_mutex);
  bool useDIYRule = false;
  try {
    //检查一下默认资源表是否存在，防止停止服务时被后台删除
    nlohmann::json optionJson = nlohmann::json::parse(option.option());
    useDIYRule = optionJson["pushRule"] == PushRule::DiyPush;
    if (useDIYRule) {
      Info("modbus diyMetricFile: {} not found!",
           m_fileManager->GetDIYFilePath());
    }
  } catch (const std::exception& e) {
    Error("parse modbus option error:{}", e.what());
    return PARAMS_ERROR;
  };
  AddAsyncUpdateResourceTask(MODBUS_START);
  int ret = ModbusService::GetInstance().Start();
  if (ret != SUCCESS_X) {
    Error("modbus start server error");
    return ret;
  }
  ret = StartValueThread();
  if (SUCCESS_X != ret) {
    Error("modbus start start value thread error");
    return ret;
  }
  Info("modbus start success");

  if (!useDIYRule && !m_regManager->CheckIOResource()) {
    // 没有IO设备提示不可用
    return RESOURCE_EMPTY_ERROR;
  }

  return SUCCESS_X;
}

int ModbusCenter::UpdateOption(const XnorthOption& option) {
  Info("modbus update with option:{}", option.DebugString());
  std::lock_guard<std::mutex> lock(m_mutex);
  if (m_id.empty()) {
    //初次/重新创建时，订阅资源变更消息
    resource::SHRCenter::GetInstance().Attach(m_regManager);
  } else {
    if (option.id() != m_id) {
      Error("modbus north get conflicting id: {} , existing: {}", m_id,
            option.id());
    }
  }

  bool startFlag = option.enable();
  int ret;
  try {
    nlohmann::json optionJson = nlohmann::json::parse(option.option());
    bool defaultPush = optionJson["pushRule"] == PushRule::DefualtPush;
    if (startFlag && m_regManager->CheckUpdate(defaultPush)) {
      AddAsyncUpdateResourceTask(MODBUS_UPDATE_ALL);
      if (defaultPush && !m_regManager->CheckIOResource()) {
        // 没有IO设备提示不可用
        return RESOURCE_EMPTY_ERROR;
      }
    }

    std::string port = optionJson["port"];
    std::string connNum = optionJson["connectNum"];
    ModbusOption opt(std::stoi(port), std::stoi(connNum));
    if (ModbusService::GetInstance().UpdateOption(opt) && startFlag) {
      ret = ModbusService::GetInstance().Start();
      if (ret != SUCCESS_X) {
        Error("modbus create server error!");
        return ret;
      }
    }
  } catch (const std::exception& e) {
    Error("parse modbus option error:{}", e.what());
    return PARAMS_ERROR;
  };
  if (startFlag && !m_runFlag) {
    ret = StartValueThread();
    if (ret != SUCCESS_X) {
      Error("modbus start value thread error!");
      return ret;
    }
  }
  m_id = option.id();

  return SUCCESS_X;
}

int ModbusCenter::StopWithOption(const XnorthOption& option) {
  Info("modbus StopOption with option:{}", option.DebugString());
  int ret = Stop();
  if (ret != SUCCESS_X) return ret;
  Info("stop modbus north success");
  return SUCCESS_X;
}

int ModbusCenter::GetOptionStatus(const XnorthOption& option, std::string& status) {
  status = m_runFlag.load() ? "SERVING" : "NOT_SERVING";
  return SUCCESS_X;
}

// as stop modbus service
int ModbusCenter::DeleteWithOption(const XnorthOption& option) {
  int ret = Stop();
  //停止观察资源
  resource::SHRCenter::GetInstance().Detach(m_regManager);
  m_id.clear();
  if (ret != SUCCESS_X) return ret;
  Info("delete modbus north success");
  return SUCCESS_X;
}

int ModbusCenter::FreeNorth() {
  int ret = Stop();
  //停止观察资源
  resource::SHRCenter::GetInstance().Detach(m_regManager);
  if (ret != SUCCESS_X) return ret;
  Info("free modbus north success");
  return SUCCESS_X;
}

int ModbusCenter::AdvanceRPCNorth(const XnorthOption& option, const std::string& url, const std::string& params,
                                std::string& result) {
  Info("modbus AdvanceRPCNorth with option:{}", option.DebugString());
  Info("modbus AdvanceRPCNorth with url:{}", url);
  Info("modbus AdvanceRPCNorth with params:{}", params);
  std::lock_guard<std::mutex> lock(m_mutex);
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
    try {
      //检查并应用自定义点表
      nlohmann::json optionJson = nlohmann::json::parse(option.option());
      bool useDIYRule = optionJson["pushRule"] == PushRule::DiyPush;
      //若上传过新的文件，前端在提交文件名的值的时候会添加一个隐藏符号来标识更新过文件
      std::string submitName = optionJson["diyMetricMap"];
      if (m_fileManager->UpdateMetricMapName(
              submitName, m_cfg->fileConf.diyFile, useDIYRule)) {
        //无论上传的文件是否生效，都要把文件名改回应该显示的名字
        optionJson["diyMetricMap"] = m_fileManager->IsUploadDiy()
                                         ? m_cfg->fileConf.diyFile
                                         : "请先上传点表";
        XnorthOption northOption;
        northOption.CopyFrom(option);
        northOption.set_option(optionJson.dump());
        result = northOption.SerializeAsString();
        return SUCCESS_X;
      }
    } catch (const std::exception& e) {
      Error("fail to parse option, exception {}.", e.what());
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

bool ModbusCenter::UpdateResource(const std::string& flag, int totalStep) {
  std::lock_guard<std::mutex> lock(m_mutex);
  std::shared_ptr<CBlockQueue<ProgressMsg>> ptrQueue;
  bool withMsg =
      (flag == MODBUS_EXPORT || flag == MODBUS_EXPORT_DIY ||
       flag == MODBUS_START) &&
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
        snprintf(buffer, 50, "正在更新资源,重试次数 %d/%d", retry,
                 m_cfg->serviceConf.maxRepostNum);
        msg.set_msg(buffer);
        ptrQueue->Push(msg);
      }

      std::this_thread::sleep_for(
          std::chrono::seconds(m_cfg->serviceConf.repostInterval));
      if (resource::SHRCenter::GetInstance().UpdateResource()) {
        m_fileManager->SetDIYFileNeedUpdate();
        m_fileManager->SetDefaultOverdue();
        return true;
      };
      Error("modbus update resource from cmdb error, retry {}/{}", retry,
            m_cfg->serviceConf.maxRepostNum);
    }
    //超过最大重试次数依然失败，日志和动画提示
    if (withMsg) {
      msg.set_status(MsgStatus::Disabled);
      msg.set_total(1);
      msg.set_current(1);
      msg.set_msg("更新失败!重启MODBUS或可能会解决问题");
      ptrQueue->Push(msg);
      MsgManager<ProgressMsg>::GetInstance().Remove(flag, false);
    }

    Error(
        "modbus give up update resource after {} retry, you'd better restart "
        "it",
        retry);
    return false;
  }
  m_fileManager->SetDIYFileNeedUpdate();
  m_fileManager->SetDefaultOverdue();
  return true;
}

int ModbusCenter::Stop() {
  std::lock_guard<std::mutex> lock(m_mutex);
  // m_runFlag将在所有服务停止之后被置为false
  if (!m_runFlag) return SUCCESS_X;
  //先停止服务，防止资源已经释放了服务还在请求
  ModbusService::GetInstance().Stop();

  m_regManager->Flush();
  m_fileManager->StopExport();
  if (m_resourceThread.joinable()) m_resourceThread.join();
  StopValueThread();
  return SUCCESS_X;
}

int ModbusCenter::StartValueThread() {
  StopValueThread();
  //订阅spotvalue队列，之后会开始收到value
  int ret = m_pl->SubscribeValue(m_valueQueue);
  if (SUCCESS_X == ret) {
    m_runFlag = true;
    std::thread thread_recv_value(&ModbusCenter::RecvSpotValue, this);
    m_valueThread.swap(thread_recv_value);
  }
  return ret;
}

void ModbusCenter::StopValueThread() {
  m_runFlag = false;
  m_pl->UnSubscribeValue(m_valueQueue);
  if (m_valueThread.joinable()) m_valueThread.join();
}

void ModbusCenter::RecvSpotValue() {
  Info("modbus start receive spot value...");

  while (m_regManager->Empty()) {
    if (!m_runFlag.load()) {
      Error("do not need to wait resource, recv spot thread exit");
      return;
    }
    //等先拉设备信息
    m_regManager->WaitResource();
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

  while (m_runFlag.load()) {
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
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  }
  Info("modbus stop receive spot value, clear reg resource");
}

//添加异步全量测点值更新任务
//全量测点值更新和导出点表使用同一线程，防止系统过载
void ModbusCenter::AddAsyncUpdateResourceTask(const std::string& flag) {
  if (flag == MODBUS_START) {
    auto msgQueue = MsgManager<ProgressMsg>::GetInstance().AddQueue(flag);
    ProgressMsg msg;
    msg.set_current(0);
    msg.set_total(1);
    msg.set_status(MsgStatus::Loading);
    msg.set_msg("等待更新文件");
    msgQueue->Push(msg);
  }
  if (m_resourceThread.joinable()) m_resourceThread.join();
  std::thread th(&RegManager::Update, m_regManager.get(), flag);
  m_resourceThread.swap(th);
}

//添加异步导出默认资源表任务
//全量测点值更新和导出点表使用同一线程，防止系统过载
void ModbusCenter::AddAsyncExportTask(bool isDiy) {
  if (m_resourceThread.joinable()) m_resourceThread.join();
  std::thread th(isDiy ? &ModbusFileManager::UpdateDIYFile
                       : &ModbusFileManager::UpdateDefaultFile,
                 m_fileManager.get());
  m_resourceThread.swap(th);
}

void ModbusCenter::AddSyncExportTask(bool isDiy) {
  if (isDiy) {
    m_fileManager->UpdateDIYFile();
  } else {
    m_fileManager->UpdateDefaultFile();
  }
}

//检查文件状态，true时不需要再调currentmsg
bool ModbusCenter::FileAvailable(const std::string& params, std::string& result,
                                 int& statusCode) {
  if (params == MODBUS_EXPORT) {
    if (m_fileManager->DefaultFileAvailable()) {
      bool resFlag = GetCurrentMsg(params, result);
      if (!resFlag) {
        ProgressMsg msg;
        msg.set_total(2);
        msg.set_current(1);
        msg.set_status(MsgStatus::Loading);
        msg.set_msg("正在导出点表");
        result = msg.SerializeAsString();
      }
      statusCode = SUCCESS_X;
      return true;
    }
  } else if (params == MODBUS_EXPORT_DIY) {
    if (m_fileManager->DIYFileAvailable()) {
      bool resFlag = GetCurrentMsg(params, result);
      if (!resFlag) {
        ProgressMsg msg;
        msg.set_total(2);
        msg.set_current(1);
        msg.set_status(MsgStatus::Loading);
        msg.set_msg("正在导出点表");
        result = msg.SerializeAsString();
      }
      statusCode = SUCCESS_X;
      return true;
    }
  } else {
    statusCode = TEMPLATE_NOT_FOUND;
    return true;
  }
  return false;
}

bool ModbusCenter::GetCurrentMsg(const std::string& id, std::string& res) {
  std::shared_ptr<CBlockQueue<ProgressMsg>> ptrQueue;
  if (!MsgManager<ProgressMsg>::GetInstance().GetQueue(id, ptrQueue))
    return true;  //延时消息队列被清除
  int retry = 3;
  while ((ptrQueue->Size() > 1 || ptrQueue->Size() == 0) && retry > 0) {
    if (ptrQueue->Size() > 1) {
      ProgressMsg msgTmp;
      ptrQueue->Pop(msgTmp);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    --retry;
  }
  if (retry <= 0 && ptrQueue->Size() == 0) {
    return false;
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