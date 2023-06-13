#include "b_center.h"

#include "alarm/b_alarm_mgr.h"
#include "common_util.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "storage/b_storage_mgr.h"

namespace xbrother {
namespace xboard {

BCenter::BCenter() {
  // m_alarmMgr = std::make_shared<BAlarmMgr>();
  // m_storageMgr = std::make_shared<StorageMgr>();
  // m_ftpServerMgr = std::make_shared<BFtpServerMgr>();
}

//平台初始化
int BCenter::InitPlatform(INorthPlatform* pl) {
  if (pl != nullptr) {
    m_pl = pl;
  } else {
    return UNKNOW_ERROR;
  }

  m_spotCache = ResourceMgr::GetInstance()->GetSpotCache();

  return SUCCESS_X;
}

void BCenter::SetCallBack() {
  m_alarmMgr->SetLssuedAlarmRuleFunc(
      [&](const std::string& reId, std::string& rule, const std::string& _type, const std::string& op) {
        return m_pl->LssuedAlarmRule(reId, rule, _type, op);
      });
}

int BCenter::SubscribeSpotValue() {
  int ret = m_pl->SubscribeValue(m_valueQueue);
  if (ret != SUCCESS_X) {
    Error("bnorth subscribeValue failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("bnorth subscribeValue success");
  return SUCCESS_X;
}

int BCenter::SubscribeEvent() {
  int ret = m_pl->SubscribeEvent(m_eventQueue);
  if (ret != SUCCESS_X) {
    Error("bnorth subscribeEvent failed:{}", getErrMsg(ret));
    return ret;
  }
  Info("bnorth subscribeEvent success");
  return SUCCESS_X;
}

int BCenter::StartPlatformThreads() {
  if (m_runFlag) return SUCCESS_X;
  m_runFlag = true;

  Info("{}", __FUNCTION__);
  int ret;
  if ((ret = SubscribeSpotValue()) != SUCCESS_X) return ret;
  if ((ret = SubscribeEvent()) != SUCCESS_X) return ret;

  if (m_valueThread.joinable()) m_valueThread.join();
  std::thread thread_recv_value(&BCenter::RecvSpotValue, this);
  m_valueThread.swap(thread_recv_value);

  if (m_eventThread.joinable()) m_eventThread.join();
  std::thread thread_recv_event(&BCenter::RecvEvent, this);
  m_eventThread.swap(thread_recv_event);

  return SUCCESS_X;
}

void BCenter::StopPlatformThreads() {
  Info("{}", __FUNCTION__);
  m_runFlag = false;
  if (m_valueThread.joinable()) m_valueThread.join();
  if (m_eventThread.joinable()) m_eventThread.join();
}

int BCenter::Control(const std::string& spot_id, const std::string& value) {
  Info("bnorth: control spot resource_id:{} value:{}", spot_id, value);
  return m_pl->Control(spot_id, value);
}

//设置报文指令参数(报文类型在commandArgs中)
int BCenter::SetCommandArg(const std::string& dirPath, const std::string& commandArgs) {
  //从body中查找Pk_Type,再将整个内容写入参数文件
  auto pos = commandArgs.find("PK_Type");
  if (pos == std::string::npos) return PARAMS_ERROR;
  pos = commandArgs.find('"', pos + 9);
  if (pos == std::string::npos) return PARAMS_ERROR;
  auto endPos = commandArgs.find('"', pos + 2);
  if (endPos == std::string::npos) return PARAMS_ERROR;
  auto pkType = commandArgs.substr(pos + 1, endPos - pos - 1);
  auto path = dirPath + "/" + pkType + ".args";
  if (!bnorth_util::SaveJsonFile(path, commandArgs)) return UNKNOW_ERROR;
  return SUCCESS_X;
}

//返回是否更新成功
bool BCenter::CheckUploadedFile(const std::string& commitedName, const std::string& targetName, const char* defaultName,
                                const std::string& sourceDir, const std::string& targetDir) {
  if (commitedName != targetName && commitedName != defaultName) {
    std::string cmd = "mv " + sourceDir + "temp/" + targetName + " " + targetDir + targetName;
    if (0 == system(cmd.c_str())) return true;
    Error("bnorth: executed command: {} failed", cmd);
    std::string rmCmd = "rm " + sourceDir + " temp/" + targetName;
    Info("bnorth: executed clear temporary file command: {}", rmCmd);
    system(rmCmd.c_str());
  }
  return false;
}

bool BCenter::CheckUploadedFile(const std::string& commitedName, const std::string& targetName, const char* defaultName,
                                const std::string& dirPath) {
  return CheckUploadedFile(commitedName, targetName, defaultName, dirPath, dirPath);
}

//字符串封装成xboard的success回包
void BCenter::AdvancedSuccess(std::string& body) {
  nlohmann::json jsonData = {{"error_code", "00"}, {"error_msg", "success"}, {"data", body}};
  body = jsonData.dump();
}

// json添加xboard的success信息
nlohmann::json BCenter::GetSuccessMsg() { return {{"error_code", "00"}, {"error_msg", "success"}}; }

//封装成xboard的Error回包
void BCenter::AdvancedError(std::string& body) {
  std::string respHeader = "{\"error_code\":\"-1\",\"error_msg\":\"";
  body.insert(body.begin(), respHeader.begin(), respHeader.end());
  body += "\"}";
}

void BCenter::RecvSpotValue() {
  pthread_setname_np(pthread_self(), "bnorth_value");

  Info("bnorth: start receive spot value...");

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
  //退出线程，自动取消订阅
  m_pl->UnSubscribeValue(m_valueQueue);
  Info("bnorth: stop receive spot value");
}

void BCenter::RecvEvent() {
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

  while (m_runFlag) {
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

//推送测点数据
void BCenter::PushValue(std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body) {
  // for (auto& spot : *body.get()) {
  //   auto handle = m_storageMgr->GetStorageHandle(spot.resource_id);
  //   if (handle) handle->Storage(spot);
  // }
}

//更新测点值
void BCenter::UpdateValue(const std::shared_ptr<SpotValue> boardValue,
                          const std::shared_ptr<std::vector<SpotValue>> spotValues) {
  m_spotCache->UpdateValue(boardValue, spotValues);
  for (auto& spot : *spotValues.get()) {
    auto handle = m_storageMgr->GetStorageHandle(spot.resource_id);
    if (handle) handle->Storage(spot);
  }
}

void BCenter::PushEvent(std::shared_ptr<EventInfo> eventInfo) {
  EventInfo ev = *eventInfo.get();
  if (ev.state.status == Status::Born) {
    m_alarmMgr->AddActiveAlarm(ev);
    auto clients = m_clientMgr->GetAllClients();
    for (auto& [key, client] : clients) {
      client->UploadAlarm(ev);
    }
  } else if (ev.state.status == Status::Recover) {
    m_alarmMgr->DelActiveAlarm(ev.guid);
  }
}

}  // namespace xboard
}  // namespace xbrother