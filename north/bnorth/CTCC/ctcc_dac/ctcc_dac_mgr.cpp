
#include "ctcc_dac_mgr.h"

#include "CTCC_center.h"
#include "ctcc_dac_convert.h"
#include "pkg/util/log/log.h"
#include "smartdoor/http/http_dac.h"
#include "smartdoor/http/http_dac_define.h"

namespace xbrother {
namespace xboard {

bool CTCCDacMgr::Init(INorthPlatform* pl, DacConf* cfg) {
  if (!cfg) return false;
  m_cfg = cfg;
  //订阅周期采集事件
  SubscribeLoopEvent("CTCCDacMgr", std::bind(&CTCCDacMgr::OnRecvDacEvent, this, std::placeholders::_1));
  m_cardMgr = std::make_shared<CTCCCardMgr>();
  m_cardMgr->Init();
  DacMgr::Init(pl);
  return true;
}

void CTCCDacMgr::Start() { m_cardMgr->Start(); }

void CTCCDacMgr::Stop() { m_cardMgr->Stop(); }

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
      deviceDoorInfo.ID = ridPair.first;
      deviceDoorInfo.DoorMaxNo = deviceDoorInfo.SmartDoorValue.size();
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
  if (!SetSmartDoorInfo2AnvanceInfo(reqInfo, req)) return false;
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
          m_cardMgr->AddCard(reqInfo.Device.ID, cardInfo);
        }
      } else if (reqInfo.ActionType == ActionTypeStr::REMOVEUSER) {
        for (auto& cardInfo : reqInfo.Device.SDoorAuthData) {
          m_cardMgr->DelCard(reqInfo.Device.ID, cardInfo.CardCode);
        }
      }
      sendInfo.Result = EnumResult::SUCCESS;
    } else {
      sendInfo.Result = EnumResult::FAILURE;
      sendInfo.FailureCode = EnmuFailure::OTHER_ERROR;
      sendInfo.FailureCause = httpResp.err_msg;
    }
    //发送给每个客户端
    for (auto clientPair : CTCCCenter::GetInstance().Context()->clientMgr->GetAllClients()) {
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

  m_cardMgr->GetAllCardFromDeviceID(sendInfo.DeviceID, sendInfo.SDoorAuthDataList);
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
   for (auto clientPair : CTCCCenter::GetInstance().Context()->clientMgr->GetAllClients()) {
     clientPair.second->SendSmartDoorUser(sendInfo);
   }
 };
 return AddAsyncDacRequest({req, onResponse});*/
}

//当资源刷新时，检查该设备是否为门禁控制器设备并加载
void CTCCDacMgr::OnResourceReplaced(size_t) {
  //目前只使用网络型门禁控制器
  // TODO 根据我方实际七段设备类型决定门禁控制器类型
  CTCCCenter::GetInstance().Context()->resourceMgr->GetAllResource(m_idMap);
  if (m_idMap.Empty()) return;
  std::shared_lock<std::shared_mutex> locker(m_idMap.m_idMtx);
  for (auto& idPair : m_idMap.m_rid2did) {
    AddDac(idPair.first, std::make_shared<HttpDac>());
  }
}

//自己订阅门禁事件和告警，转化参数对象，分发到各个客户端
void CTCCDacMgr::OnRecvDacEvent(const AdvanceInfo& resp) {
  auto reqInfo = AdvanceInfo2SendDoorEventInfo(resp);
  //发送给每个客户端
  for (auto clientPair : CTCCCenter::GetInstance().Context()->clientMgr->GetAllClients()) {
    clientPair.second->SendDoorEvent(reqInfo);
  }
}

//每个周期检查一次时间组和卡
void CTCCDacMgr::CheckCard() {}

bool CTCCDacMgr::SetSmartDoorInfo2AnvanceInfo(const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {
  if (setInfo.Device.ID.empty() || setInfo.Device.SDoorAuthData.empty()) {
    Error("bnorth:'Device' param error ! devicedID = {},SDoorAuthData size = {}", setInfo.Device.ID,
          setInfo.Device.SDoorAuthData.size());
    return false;
  }
  std::string deviceID = m_idMap.Did2Rid(setInfo.Device.ID);
  if (deviceID.empty()) {
    Error("bnorth:deviceID = {} is not found !", setInfo.Device.ID);
    return false;
  }

  if (setInfo.ActionType == ActionTypeStr::OPEND || setInfo.ActionType == ActionTypeStr::CLOSE) {
    dac_convert::SetDoorStateRequest(deviceID, setInfo, advanceInfo);
  } else if (setInfo.ActionType == ActionTypeStr::RESET) {
    dac_convert::ResetRequest(deviceID, setInfo, advanceInfo);
  } else if (setInfo.ActionType == ActionTypeStr::ADDUSER) {
    dac_convert::AddUserRequest(deviceID, setInfo, advanceInfo);
  } else if (setInfo.ActionType == ActionTypeStr::REMOVEUSER) {
    dac_convert::RemoveUserRequest(deviceID, setInfo, advanceInfo);
  } else if (setInfo.ActionType == ActionTypeStr::RESET) {
    dac_convert::ResetRequest(deviceID, setInfo, advanceInfo);
  } else {
    Error("bnorth:'ActionType' param error ! ActionType = {}", setInfo.ActionType);
    return false;
  }
  return true;
}

SendDoorEventInfo CTCCDacMgr::AdvanceInfo2SendDoorEventInfo(const AdvanceInfo& advanceInfo) {}

}  // namespace xboard
}  // namespace xbrother