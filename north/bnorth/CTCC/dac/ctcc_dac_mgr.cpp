
#include "ctcc_dac_mgr.h"

namespace xbrother {
namespace xboard {

bool CTCCDacMgr::Init(DacConf* cfg) {
  if (!cfg) return false;
  m_cfg = cfg;
}

void CTCCDacMgr::Start() {}

void CTCCDacMgr::Stop() {}

void CTCCDacMgr::Clear() {}

//检查该设备是否为门禁控制器设备并加载
bool CTCCDacMgr::FilterResource(const DeviceProxy<std::vector<std::string>>& deviceSpots) {}

bool CTCCDacMgr::GetAllDoor(DeviceList<SmartDoorDevice>& deviceList) {}

//每个周期检查一次时间组和卡
void CTCCDacMgr::CheckCard() {}

}  // namespace xboard
}  // namespace xbrother