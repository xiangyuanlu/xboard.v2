
#include "ctcc_dac_mgr.h"

#include "CTCC_center.h"
#include "smartdoor/http/http_dac.h"
#include "smartdoor/http/http_dac_define.h"

namespace xbrother {
namespace xboard {

bool CTCCDacMgr::Init(DacConf* cfg) {
  if (!cfg) return false;
  m_cfg = cfg;
  SubscribeLoopEvent();
  return true;
}

void CTCCDacMgr::Start() {}

void CTCCDacMgr::Stop() {}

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
    req.param = ridPair.first;
    req.url = DacRequestURL::GET_DOORPARA;
    std::string resp;
    ret = SyncDacRequest(req, resp);
    if (ret != 0) return ret;
    // TODO:将resp转化成相应的门数据
    //  deviceList.devices.emplace_back();
  }
  return ret;
}

//智能门禁控制、授权
bool CTCCDacMgr::SetDoorEvent(const SetSmartDoorInfo& setInfo) {
  //转化成相应的门禁请求数据，添加回调
  AdvanceInfo req;
  if (!SetReq2AnvanceInfo(setInfo, req)) return false;
  // TODO:将setInfo转化成相应的req，解析返回的内容并通过client发送给SC
  auto onResponse = [setInfo](const AdvanceInfo& resp) {
    HttpDacResponse httpResp;
    xpack102::json::decode(resp.body, httpResp);
    CommSmartDoorSetInfo reqInfo;
    reqInfo.SUID = setInfo.SUID;
    reqInfo.ActionID = setInfo.ActionID;
    reqInfo.DeviceID = setInfo.Device.ID;
    if (HTTP_DAC_SUCCESS == httpResp.err_code) {
      reqInfo.Result = EnumResult::SUCCESS;
    } else {
      reqInfo.Result = EnumResult::FAILURE;
      reqInfo.FailureCode = EnmuFailure::OTHER_ERROR;
      reqInfo.FailureCause = httpResp.err_msg;
    }
    //发送给每个客户端
    for (auto clientPair : CTCCCenter::GetInstance().Context()->clientMgr->GetAllClients()) {
      clientPair.second->SendDoorEvent(reqInfo);
    }
  };

  return AddAsyncDacRequest({req, onResponse});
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

//自己订阅事件，转化参数对象，分发到各个客户端
void CTCCDacMgr::OnRecvDacEvent(const AdvanceInfo& resp) {}

//每个周期检查一次时间组和卡
void CTCCDacMgr::CheckCard() {}

bool CTCCDacMgr::SetSmartDoorInfo2AnvanceInfo(const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo) {}

}  // namespace xboard
}  // namespace xbrother