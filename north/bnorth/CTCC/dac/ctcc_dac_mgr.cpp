
#include "ctcc_dac_mgr.h"

namespace xbrother {
namespace xboard {

bool CTCCDacMgr::Init() {}

void CTCCDacMgr::Start() {}

void CTCCDacMgr::Stop() {}

void CTCCDacMgr::Clear() {}

//检查该设备是否为门禁控制器设备并加载
bool CTCCDacMgr::FilterResource(const DeviceProxy<std::vector<std::string>>& deviceSpots) {}

//每个周期检查一次时间组和卡
void CTCCDacMgr::CheckCard() {}

}  // namespace xboard
}  // namespace xbrother