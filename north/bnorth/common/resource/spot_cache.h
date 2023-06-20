// 只维护使用的测点，使用本地系统编码
#pragma once
#include <functional>
#include <shared_mutex>

#include "spot_resource.h"

namespace xbrother {
namespace xboard {

using Rid2SpotData = std::unordered_map<std::string, std::shared_ptr<BSpotValue>>;

// using ValueUpdateCallback = std::function<void(const std::string&, const SpotProxy<SpotValuePtr>&)>;

class SpotCache {
 public:
  std::shared_ptr<BSpotValue> SetSpot(const std::string& resourceID);

  bool OnDeviceDeleted(const std::string& resourceID);

  void UpdateValue(const std::shared_ptr<SpotValue>& boardInfo,
                   const std::shared_ptr<std::vector<SpotValue>>& spotValues);

  //测点告警和恢复时均需要调用
  bool SetSpotAlarm(const std::string& resourceID, int alarmLevel);

  void Clear();

 private:
  // local设备resourceID-同设备的一组测点值
  std::unordered_map<std::string, Rid2SpotData> m_localDeviceSpots;
  std::shared_mutex m_mtx;
};

}  // namespace xboard
}  // namespace xbrother