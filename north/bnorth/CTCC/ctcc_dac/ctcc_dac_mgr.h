/*电信集团门禁控制器业务
缓存B接口的卡信息，周期地检查卡是否过期并删除
周期地矫正授权组信息

直接提供对B接口访问的接口
*/
#pragma once

#include <memory>

#include "CTCC_message.h"
#include "ctcc_card_mgr.h"
#include "ctcc_dac_define.h"
#include "ctcc_dac_id_map.h"
#include "smartdoor/dac_mgr.h"

namespace xbrother {
namespace xboard {

class CTCCDacMgr : public DacMgr {
 public:
 CTCCDacMgr() = default;
  ~CTCCDacMgr() = default;
  bool Init(INorthPlatform* pl, DacConf* cfg);

  void Start();

  void Stop();

  void Clear();

 public:
  int GetAllDoor(DeviceList<SmartDoorDevice>& deviceList);

  bool SetSmartDoor(const SetSmartDoorInfo& reqInfo);

  bool GetSmartDoorUser(const GetSmartDoorUserInfo& reqInfo);

 private:
  void OnResourceReplaced(size_t);

  void OnRecvDacEvent(const AdvanceInfo& resp);

  void CheckCard();

  bool SetSmartDoorInfo2AnvanceInfo(const SetSmartDoorInfo& setInfo, AdvanceInfo& advanceInfo);

  SendDoorEventInfo AdvanceInfo2SendDoorEventInfo(const AdvanceInfo& advanceInfo);

 private:
  DacConf* m_cfg;
  CTCCDacIDMap m_idMap;
  // std::unordered_map<std::string, std::unordered_map<std::string, SCardAuth>> m_cards;  //
  // DeviceID-CardCode-SCardAuth std::shared_mutex m_cardMtx;
  std::shared_ptr<CTCCCardMgr> m_cardMgr;
};

}  // namespace xboard
}  // namespace xbrother