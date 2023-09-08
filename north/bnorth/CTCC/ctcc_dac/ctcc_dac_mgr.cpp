#include "ctcc_dac_mgr.h"

#include "CTCC_context.h"
#include "ctcc_dac_convert.h"
#include "pkg/util/log/log.h"
#include "smartdoor/http/http_dac.h"
#include "src/common_util.h"

namespace xbrother {
namespace xboard {

bool CTCCDacMgr::Init(CTCCContext* context) {
  if (!context || !context->resourceMgr) return false;
  m_context = context;
  m_idMap.Init(&m_context->cfg->dacConf.deviceHLTypes);
  //订阅资源表变更
  m_context->resourceMgr->RegisterClearNotic("CTCCDacMgr", std::bind(&CTCCDacMgr::Clear, this));
  m_context->resourceMgr->RegisterFinishNotice("CTCCDacMgr",
                                               std::bind(&CTCCDacMgr::OnResourceReplaced, this, std::placeholders::_1));
  //订阅周期采集事件
  SubscribeLoopEvent("CTCCDacMgr", std::bind(&CTCCDacMgr::OnRecvDacEvent, this, std::placeholders::_1));
  m_cardMgr.Init(m_context->cfg->commonConf.BNorthHome);
  m_cardMgr.SetDelCardCallBack(
      [this](const std::string& deviceID, const std::string& cardNo) { return DelExpiedCard(deviceID, cardNo); });
  //直接启动
  // Start();
  return true;
}

void CTCCDacMgr::Start() {
  StartEventThreads();
  m_cardMgr.Start();
}

void CTCCDacMgr::Stop() {
  StopEventThreads();
  m_cardMgr.Stop();
}

void CTCCDacMgr::Clear() {
  m_idMap.Clear();
  DacMgr::Clear();
}

//获取所有门禁控制器下的门
int CTCCDacMgr::GetAllDoor(DeviceList<SmartDoorDevice>& deviceList) {
  // deviceList.devices.
  int ret = 0;
  for (auto& ridPair : m_idMap.m_rid2did) {
    AdvanceInfo req;
    dac_convert::GetDoorInfo(ridPair.first, req);
    std::string resp;
    ret = SyncDacRequest(req, resp);
    if (ret != 0) return ret;
    SmartDoorDevice deviceDoorInfo;
    HttpDacResponse<> msg;
    if (dac_convert::String2DoorInfo(resp, msg, deviceDoorInfo.SmartDoorValue)) {
      deviceDoorInfo.ID = ridPair.second;
      deviceDoorInfo.DoorMaxNo = std::to_string(deviceDoorInfo.SmartDoorValue.size());
      deviceList.devices.push_back(deviceDoorInfo);
    } else {
      Error("bnorth: get door:decice = {}  error,err_code = {},err_msg = {}", ridPair.first, msg.err_code, msg.err_msg);
    }
  }
  return ret;
}

//智能门禁控制、授权
bool CTCCDacMgr::SetSmartDoor(const SetSmartDoorInfo& reqInfo) {
  //转化成相应的门禁请求数据，添加回调
  AdvanceInfo req;
  if (!SetSmartDoorInfo2AnvanceInfo(reqInfo, req)) {
    if (!reqInfo.Device.SDoorAuthData.empty()) {
      Error("bnorth: SetSmartDoor error, mgs: {}", xpack102::json::encode(reqInfo.Device));
    }
    return false;
  }
  auto onResponse = [this, reqInfo](const AdvanceInfo& resp) {
    HttpDacResponse httpResp;
    xpack102::json::decode(resp.body, httpResp);
    SendSmartDoorInfo sendInfo;
    sendInfo.SUID = reqInfo.SUID;
    sendInfo.ActionID = reqInfo.ActionID;
    sendInfo.DeviceID = reqInfo.Device.ID;
    if (HTTP_DAC_SUCCESS == httpResp.err_code) {
      if (reqInfo.ActionType == ActionTypeStr::ADDUSER) {
        for (auto& cardInfo : reqInfo.Device.SDoorAuthData) {
          m_cardMgr.AddCard(reqInfo.Device.ID, cardInfo);
        }
      } else if (reqInfo.ActionType == ActionTypeStr::REMOVEUSER) {
        for (auto& cardInfo : reqInfo.Device.SDoorAuthData) {
          m_cardMgr.DelCard(reqInfo.Device.ID, cardInfo.CardCode);
        }
      } else if (reqInfo.ActionType == ActionTypeStr::RESET) {
        m_cardMgr.ClearCard(reqInfo.Device.ID);
      }
      sendInfo.Result = EnumResult::SUCCESS;
    } else {
      sendInfo.Result = EnumResult::FAILURE;
      sendInfo.FailureCode = EnmuFailure::OTHER_ERROR;
      sendInfo.FailureCause = httpResp.err_msg;
    }
    //发送给每个客户端
    for (auto clientPair : m_context->clientMgr->GetAllClients()) {
      clientPair.second->SendSmartDoor(sendInfo);
    }
  };

  return AddAsyncDacRequest({req, onResponse});
}

//获取门禁卡(授权信息)
bool CTCCDacMgr::GetSmartDoorUser(const GetSmartDoorUserInfo& reqInfo) {
  //直接从配置文件拿
  SendSmartDoorUserInfo sendInfo;
  sendInfo.SUID = reqInfo.SUID;
  sendInfo.ActionID = reqInfo.ActionID;
  sendInfo.DeviceID = reqInfo.DeviceID;

  m_cardMgr.GetAllCardFromDeviceID(sendInfo.DeviceID, sendInfo.SDoorAuthDataList);
  sendInfo.EndNumber = sendInfo.SDoorAuthDataList.size();
  sendInfo.IsComplete = 1;
  return true;

  /*//转化成相应的门禁请求数据，添加回调
  AdvanceInfo req;
  std::string deviceID = m_idMap.Did2Rid(reqInfo.DeviceID);
  if (deviceID.empty()) {
    Error("bnorth:deviceID = {} is not found !", setInfo.Device.ID);
    return fasle;
  }
 dac_convert::GetDoorCard(deviceID, req);
 auto onResponse = [reqInfo](const AdvanceInfo& resp) {
   // TODO验证json格式
   HttpDacResponse<std::vector<HttpDACCard>> httpResp;
   xpack102::json::decode(resp.body, httpResp);
   SendSmartDoorUserInfo sendInfo;
   sendInfo.SUID = reqInfo.SUID;
   sendInfo.ActionID = reqInfo.ActionID;
   sendInfo.DeviceID = reqInfo.Device.ID;
   // TODO:转化报文内容
   if (HTTP_DAC_SUCCESS == httpResp.err_code) {
   }
   //发送给每个客户端
   for (auto clientPair : m_context->clientMgr->GetAllClients()) {
     clientPair.second->SendSmartDoorUser(sendInfo);
   }
 };
 return AddAsyncDacRequest({req, onResponse});*/
}

void CTCCDacMgr::StartEventThreads() {
  if (m_runFlag) return;
  m_runFlag = true;

  std::thread onceTh(&CTCCDacMgr::RunOneTimeEvent, this);
  m_onceEventThread.swap(onceTh);
  std::thread loopTh(&CTCCDacMgr::RunLoopEvent, this);
  m_loopEventThread.swap(loopTh);
  Info("bnorth: CTCCDacMgr StartEventThreads with config: {} success", xpack102::json::encode(m_context->cfg->dacConf));
}

void CTCCDacMgr::StopEventThreads() {
  m_runFlag = false;
  m_noEmptyVar.notify_all();
  m_runVar.notify_all();
  if (m_loopEventThread.joinable()) m_loopEventThread.join();
  if (m_onceEventThread.joinable()) m_onceEventThread.join();
  Info("bnorth: dac manager StopEventThreads success");
}

//周期采集门禁事件
void CTCCDacMgr::RunLoopEvent() {
  pthread_setname_np(pthread_self(), "dac_loop_event");
  while (m_runFlag) {
    ProcessLoopEvent();
    //等待下一轮
    std::unique_lock<std::mutex> lock(m_runMtx);
    m_runVar.wait_for(lock, std::chrono::milliseconds(m_context->cfg->dacConf.eventCycle_ms));
  }
  Info("bnorth: dac event process thread exit");
}

//通知机制处理门禁请求
void CTCCDacMgr::RunOneTimeEvent() {
  pthread_setname_np(pthread_self(), "dac_once_event");
  while (m_runFlag) {
    ProcessOneTimeEvent();
    std::unique_lock<std::mutex> lock(m_oneTimeMtx);
    //没有事件就一直挂起
    m_noEmptyVar.wait(lock);
  }
  Info("bnorth: dac request process thread exit");
}

//当资源刷新时，检查该设备是否为门禁控制器设备并加载
void CTCCDacMgr::OnResourceReplaced(size_t) {
  //目前只使用网络型门禁控制器
  // TODO 根据我方实际七段设备类型决定门禁控制器类型
  m_context->resourceMgr->GetAllResource(m_idMap);
  if (m_idMap.Empty()) {
    Stop();
    return;
  }
  {
    std::shared_lock<std::shared_mutex> locker(m_idMap.m_idMtx);
    for (auto& idPair : m_idMap.m_rid2did) {
      Info("bnorth: add dac device ResourceID:{} DeviceID:{}", idPair.first, idPair.second);
      AddDac(idPair.first, std::make_shared<HttpDac>(idPair.first, [this](const AdvanceInfo& req, std::string& resp) {
               return SyncDacRequest(req, resp);
             }));
    }
  }

  Start();
  SetDefaultTimeGroup();
}

//自己订阅门禁事件和告警，转化参数对象，分发到各个客户端
void CTCCDacMgr::OnRecvDacEvent(const AdvanceInfo& resp) {
  SendDoorEventInfo reqInfo;
  if (!AdvanceInfo2SendDoorEventInfo(resp, reqInfo)) return;
  //发送给每个客户端
  for (auto clientPair : m_context->clientMgr->GetAllClients()) {
    clientPair.second->SendDoorEvent(reqInfo);
  }
}

bool CTCCDacMgr::SetSmartDoorInfo2AnvanceInfo(const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
  if (setInfo.Device.ID.empty() || setInfo.Device.SDoorAuthData.empty()) {
    Error("bnorth: SetSmartDoorInfo param error! DeviceID = {}, SDoorAuthData size = {}", setInfo.Device.ID,
          setInfo.Device.SDoorAuthData.size());
    return false;
  }
  std::string targetDacRid;
  if (!m_idMap.Did2Rid(setInfo.Device.ID, targetDacRid)) {
    Error("bnorth: target Dac-Device deviceID = {} not exist!", setInfo.Device.ID);
    return false;
  }

  if (setInfo.ActionType == ActionTypeStr::OPEN || setInfo.ActionType == ActionTypeStr::CLOSE) {
    return SetValidDoorState(targetDacRid, setInfo, advanceInfo);
  } else if (setInfo.ActionType == ActionTypeStr::RESET) {
    return dac_convert::ResetRequest(targetDacRid, setInfo, advanceInfo);
  } else if (setInfo.ActionType == ActionTypeStr::ADDUSER) {
    return dac_convert::AddUserRequest(targetDacRid, setInfo, advanceInfo);
  } else if (setInfo.ActionType == ActionTypeStr::REMOVEUSER) {
    return dac_convert::RemoveUserRequest(targetDacRid, setInfo, advanceInfo);
  } else if (setInfo.ActionType == ActionTypeStr::RESET) {
    return dac_convert::ResetRequest(targetDacRid, setInfo, advanceInfo);
  }
  Error("bnorth: SetSmartDoorInfo param error! ActionType = {}", setInfo.ActionType);
  return false;
}

bool CTCCDacMgr::SetValidDoorState(const std::string& reID, const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
  if (reID.empty() || setInfo.Device.SDoorAuthData.empty()) return false;
  advanceInfo.resourceID = reID;
  advanceInfo.url = DacRequestURL::SET_DOOR_STATE;
  ControlDoors controls;
  bool success = false;
  for (auto& controlInfo : setInfo.Device.SDoorAuthData) {
    if (!m_cardMgr.ValidCard(setInfo.Device.ID, controlInfo.CardCode, controlInfo.DoorNo)) {
      Error("bnorth: invalid card. msg:deviceID={},cardCode={},doorNo={}", setInfo.Device.ID, controlInfo.CardCode,
            controlInfo.DoorNo);
      continue;
    }

    DoorInfo doorInfo;
    if (setInfo.ActionType == ActionTypeStr::OPEN)
      doorInfo.state = DoorState::OPEN;
    else if (setInfo.ActionType == ActionTypeStr::CLOSE)
      doorInfo.state = DoorState::CLOSE;

    doorInfo.open_method = OpenMetlod::PLATFORM;
    doorInfo.block = DoorBlock::NOT_BLOCK;
    doorInfo.door = std::atoi(controlInfo.DoorNo.c_str());
    controls.doorStates.push_back(doorInfo);
    success = true;
  }
  // advanceInfo.body = xpack102::json::encode(controls);
  auto strJS = xpack102::json::encode(controls);
  nlohmann::json js = nlohmann::json::parse(strJS);
  auto bodyJs = js["doorStates"];
  advanceInfo.body = bodyJs.dump();
  return success;
}

bool CTCCDacMgr::AdvanceInfo2SendDoorEventInfo(const AdvanceInfo& advanceInfo, SendDoorEventInfo& reqInfo) {
  HttpDacResponse<DacEventData> dacData;
  xpack102::json::decode(advanceInfo.body, dacData);
  //非管理的门禁控制器（不应该发生）
  std::string did;
  if (!m_idMap.Rid2Did(advanceInfo.resourceID, did)) {
    Error("bnorth: try transform dac events ResourceID={} without the scope of management", advanceInfo.resourceID);
    return false;
  }
  //统计事件数量，以确定序号
  int alarmNum = dacData.data.alarm.size(), recordNum = dacData.data.record.size();
  //没有事件上报
  if (alarmNum == 0 && recordNum == 0) return false;
  //事件序号
  //计算上一次上报的事件序号
  int serialNo = dacData.data.alarm_last_get + dacData.data.record_last_get - alarmNum - recordNum;
  //转化事件
  for (const auto& sData : dacData.data.record) {
    serialNo++;
    SDoorEvent doorEvent;
    doorEvent.DeviceID = did;
    doorEvent.SerialNo = bnorth_util::PaddingLeftZeros(std::to_string(serialNo), 10);
    dac_convert::DacRecord2SDoorEvent(sData, doorEvent);
    reqInfo.SDoorEventList.emplace_back(doorEvent);
  }
  for (const auto& sData : dacData.data.alarm) {
    serialNo++;
    SDoorEvent doorEvent;
    doorEvent.DeviceID = did;
    doorEvent.SerialNo = bnorth_util::PaddingLeftZeros(std::to_string(serialNo), 10);
    dac_convert::DacAlarm2SDoorEvent(sData, doorEvent);
    reqInfo.SDoorEventList.emplace_back(doorEvent);
  }
  reqInfo.SUID = m_context->cfg->localInfoConf.SUID;
  return true;
}

void CTCCDacMgr::SetDefaultTimeGroup() {
  int ret = 0;
  for (auto& ridPair : m_idMap.m_rid2did) {
    AdvanceInfo req;
    //设在时间组序号0为默认的全天时间组
    dac_convert::SetTimeGroup(ridPair.first, 0, req);
    std::string resp;
    ret = SyncDacRequest(req, resp);
    if (ret != SUCCESS_X) {
      Error("bnorth: set default timegroup fail: deviceID={}", ridPair.first);
    } else {
      Info("bnorth: set default timegroup success: deviceID={}", ridPair.first);
    }
  }
}

int CTCCDacMgr::DelExpiedCard(const std::string& deviceID, const std::string& cardNo) {
  if (deviceID.empty() || cardNo.empty()) return PARAMS_ERROR;
  AdvanceInfo advanceInfo;
  if (!m_idMap.Did2Rid(deviceID, advanceInfo.resourceID)) return PARAMS_ERROR;
  advanceInfo.url = DacRequestURL::DEL_CARD;
  DelCard delCard;
  delCard.card_no = cardNo;
  advanceInfo.body = xpack102::json::encode(delCard);
  std::string resp;
  int ret = SyncDacRequest(advanceInfo, resp);
  if (ret != SUCCESS_X) {
    Error("bnorth: del expied card fail: deviceID={}, cardNo={}", advanceInfo.resourceID, cardNo);
  } else {
    Error("bnorth: del expied card success: deviceID={}, cardNo={}", advanceInfo.resourceID, cardNo);
  }
  return ret;
}

}  // namespace xboard
}  // namespace xbrother