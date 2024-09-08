#include "ctcc_dac_mgr.h"

#include <cctype>

#include "CTCC_context.h"
#include "ctcc_dac_convert.h"
#include "pkg/util/log/log.h"
#include "smartdoor/http/http_dac.h"
#include "src/common_util.h"

namespace xbrother {
namespace xboard {

bool CTCCDacMgr::Init(CTCCContext* context) {
  if (!context || !context->resourceMgr || !context->cfg) return false;
  m_context = context;
  m_maxCardNumberSize = m_context->cfg->dacConf.cardType * 3;
  m_idMap.Init(&m_context->cfg->dacConf.deviceType);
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
      deviceDoorInfo.DoorMaxNo = deviceDoorInfo.SmartDoorValue.size();
      deviceList.devices.push_back(deviceDoorInfo);
    } else {
      Error("bnorth: get door:decice={} error, err_code={}, err_msg={}", ridPair.first, msg.err_code, msg.err_msg);
    }
  }
  return ret;
}

//智能门禁控制、授权
bool CTCCDacMgr::SetSmartDoor(const SetSmartDoorInfo& reqInfo) {
  //转化成相应的门禁请求数据，添加回调
  AdvanceInfo req;
  if (reqInfo.Device.ID.empty() || reqInfo.Device.SDoorAuthData.empty() ||
      !SetSmartDoorInfo2AnvanceInfo(reqInfo, req)) {
    Error("bnorth: SetSmartDoor param error, mgs={}", xpack102::json::encode(reqInfo));
    return false;
  }
  Info("SetSmartDoor Bnorth: reqInfo={}", xpack102::json::encode(reqInfo));
  Info("SetSmartDoor http dac: reqInfo={}", req.body);
  auto onResponse = [this, reqInfo](const AdvanceInfo& resp) {
    HttpDacResponse httpResp;
    xpack102::json::decode(resp.body, httpResp);
    SendSmartDoorInfo sendInfo;
    sendInfo.SUID = reqInfo.SUID;
    sendInfo.ActionID = reqInfo.ActionID;
    sendInfo.DeviceID = reqInfo.Device.ID;
    if (HTTP_DAC_SUCCESS == httpResp.err_code) {
      if (reqInfo.ActionType == ActionTypeStr::ADDUSER) {
        auto cardInfo = reqInfo.Device.SDoorAuthData.front();
        // cardInfo.CardNumber = bnorth_util::TrimLeftZero(cardInfo.CardNumber);
        m_cardMgr.AddCard(reqInfo.Device.ID, cardInfo);
        // for (auto& cardInfo : reqInfo.Device.SDoorAuthData) {
        //   m_cardMgr.AddCard(reqInfo.Device.ID, cardInfo);
        // }
      } else if (reqInfo.ActionType == ActionTypeStr::REMOVEUSER) {
        // auto cardNumber = bnorth_util::TrimLeftZero(reqInfo.Device.SDoorAuthData.front().CardNumber);
        auto cardNumber = reqInfo.Device.SDoorAuthData.front().CardNumber;
        m_cardMgr.DelCard(reqInfo.Device.ID, cardNumber);
        // for (auto& cardInfo : reqInfo.Device.SDoorAuthData) {
        //   m_cardMgr.DelCard(reqInfo.Device.ID, cardInfo.CardCode);
        // }
      } else if (reqInfo.ActionType == ActionTypeStr::RESET) {
        m_cardMgr.ClearCard(reqInfo.Device.ID);
      }
      sendInfo.Result = EnumResult::SUCCESS;
    } else {
      sendInfo.Result = EnumResult::FAILURE;
      sendInfo.FailureCode = EnmuFailure::OTHER_ERROR;
      sendInfo.FailureCause = httpResp.err_msg;
      Error("bnorth: SetSmartDoor: DeviceID={} error, err_code={}, err_msg={}", sendInfo.DeviceID, httpResp.err_code,
            httpResp.err_msg);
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
  //转化成相应的门禁请求数据，添加回调
  AdvanceInfo req;
  std::string targetDacRid;
  if (!m_idMap.Did2Rid(reqInfo.DeviceID, targetDacRid)) {
    Error("bnorth: target Dac-Device deviceID = {} not exist!", reqInfo.DeviceID);
    return false;
  }
  dac_convert::GetDoorCard(targetDacRid, req);
  auto onResponse = [this, reqInfo](const AdvanceInfo& resp) {
    HttpDacResponse<std::vector<HttpDACCard>> httpResp;
    xpack102::json::decode(resp.body, httpResp);

    SendSmartDoorUserInfo sendInfo;
    sendInfo.SUID = reqInfo.SUID;
    sendInfo.ActionID = reqInfo.ActionID;
    sendInfo.DeviceID = reqInfo.DeviceID;
    //使用从门禁控制器获取的卡信息矫正B接口的卡信息
    for (auto& dacCard : httpResp.data) {
      //只返回同时存在于两个模块中的
      SCardAuth sCard;
      if (m_cardMgr.GetCard(sendInfo.DeviceID, dacCard.card_no, sCard)) sendInfo.SDoorAuthDataList.emplace_back(sCard);
    }
    sendInfo.EndNumber = sendInfo.SDoorAuthDataList.size();
    sendInfo.IsComplete = 1;
    //发送给每个客户端
    for (auto clientPair : m_context->clientMgr->GetAllClients()) {
      clientPair.second->SendSmartDoorUser(sendInfo);
    }
  };
  return AddAsyncDacRequest({req, onResponse});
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
  if (!m_idMap.Did2Rid(setInfo.Device.ID, advanceInfo.resourceID)) {
    Error("bnorth: target Dac-Device deviceID = {} not exist!", setInfo.Device.ID);
    return false;
  }

  if (setInfo.ActionType == ActionTypeStr::OPEN || setInfo.ActionType == ActionTypeStr::CLOSE) {
    return dac_convert::SetDoorStateRequest(setInfo, advanceInfo);
  } else if (setInfo.ActionType == ActionTypeStr::ADDUSER) {
    SetDefaultTimeGroup();
    return SetSmartDoorInfo2AddCard(setInfo, advanceInfo);
  } else if (setInfo.ActionType == ActionTypeStr::REMOVEUSER) {
    return SetSmartDoorInfo2RemoveCard(setInfo, advanceInfo);
  } else if (setInfo.ActionType == ActionTypeStr::RESET) {
    return dac_convert::ResetRequest(setInfo, advanceInfo);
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
    if (!doorEvent.CardNumber.empty()) {
      //读取相应的CardCode
      SCardAuth sCard;
      if (m_cardMgr.GetCard(did, doorEvent.CardNumber, sCard)) {
        doorEvent.CardCode = sCard.CardCode;
      }
    }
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

bool CTCCDacMgr::SetSmartDoorInfo2AddCard(const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
  advanceInfo.url = DacRequestURL::ADD_CARD;

  auto& oneCard = setInfo.Device.SDoorAuthData.front();
  // auto cardNumber = bnorth_util::TrimLeftZero(oneCard.CardNumber);
  auto cardNumber = oneCard.CardNumber;
  if (!ValidCardNumber(cardNumber)) {
    Error("bnorth: invalid CardNumber:{}", cardNumber);
    return false;
  }
  //需要是适配多张卡同时添加
  HttpDACCard addCard;
  if (oneCard.DoorNo.empty()) {
    addCard.door = {1, 2, 3, 4};
  } else {
    addCard.door.push_back(atoi(oneCard.DoorNo.c_str()));
  }
  addCard.user_name = m_context->cfg->dacConf.defaultUser;
  addCard.password = m_context->cfg->dacConf.defaultPwd;
  int timeGroup = m_context->cfg->dacConf.defaultTimeGroup;
  timeGroup = std::max(timeGroup, 0);
  timeGroup = std::min(timeGroup, 12);
  addCard.group_no = timeGroup;
  addCard.card_flag = CardFlag::NORMAL;
  addCard.card_no = cardNumber;
  advanceInfo.body = xpack102::json::encode(addCard);
  return true;
}

bool CTCCDacMgr::SetSmartDoorInfo2RemoveCard(const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
  //需要是适配多张卡同时删除，需要发多个删除指令
  advanceInfo.url = DacRequestURL::DEL_CARD;
  // auto cardNumber = bnorth_util::TrimLeftZero(setInfo.Device.SDoorAuthData.front().CardNumber);
  auto cardNumber = setInfo.Device.SDoorAuthData.front().CardNumber;
  if (!ValidCardNumber(cardNumber)) {
    Error("bnorth: invalid CardNumber:{}", cardNumber);
    return false;
  }
  DelCard delCard;
  delCard.card_no = cardNumber;
  advanceInfo.body = xpack102::json::encode(delCard);
  return true;
}

//检查卡序号是否有效
bool CTCCDacMgr::ValidCardNumber(const std::string& cardNumber) {
  if (cardNumber.empty() || cardNumber.size() > m_maxCardNumberSize) return false;
  return std::all_of(cardNumber.begin(), cardNumber.end(), ::isdigit);
}

void CTCCDacMgr::SetDefaultTimeGroup() {
  int ret = 0;
  for (auto& ridPair : m_idMap.m_rid2did) {
    AdvanceInfo req;
    //设在时间组序号0为默认的全天时间组
    int timeGroup = m_context->cfg->dacConf.defaultTimeGroup;
    timeGroup = std::max(timeGroup, 0);
    timeGroup = std::min(timeGroup, 12);
    dac_convert::SetTimeGroup(ridPair.first, timeGroup, req);
    std::string resp;
    ret = SyncDacRequest(req, resp);
    if (ret != SUCCESS_X) {
      Error("bnorth: set default timegroup fail: deviceID={},msg={}", ridPair.first,resp);
    } else {
      Info("bnorth: set default timegroup success: deviceID={},msg={}", ridPair.first,resp);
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