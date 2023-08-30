/*电信集团门禁控制器业务
缓存B接口的卡信息，周期地检查卡是否过期并删除
周期地矫正授权组信息
*/
#pragma once

#include "ctcc_dac_define.h"
#include "resource/resource_proxy.h"
#include "smartdoor/dac_mgr.h"

namespace xbrother {
namespace xboard {

class CTCCDacMgr : public DacMgr {
 public:
  bool Init();

  void Start();

  void Stop();

  void Clear();

  bool FilterResource(const DeviceProxy<std::vector<std::string>>& deviceSpots);

 private:
  void CheckCard();

 private:
  DacConf* m_cfg;
  std::unordered_map<std::string, std::string> m_did2rid;
  std::unordered_map<std::string, std::string> m_rid2did;
  std::shared_mutex m_idMtx;
  std::unordered_map<std::string, std::unordered_map<std::string, SCardAuth>> m_cards;  // DeviceID-CardCode-SCardAuth
  std::shared_mutex m_cardMtx;
};

}  // namespace xboard
}  // namespace xbrother