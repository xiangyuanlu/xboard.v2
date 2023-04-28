// 只维护使用的测点
#pragma once
#include <shared_mutex>

#include "pkg/boarddef/spot_value.h"
#include "resource_proxy.h"

namespace xbrother {
namespace xboard {

struct SpotData {
  SpotValue spotValue;
  std::shared_ptr<void> extraData;
};

using SpotValuePtr = std::shared_ptr<SpotData>;
using Rid2SpotData = std::unordered_map<std::string_view, SpotValuePtr>;
using ThirdDeviceProxyMap = std::unordered_map<std::string_view, DeviceProxy<SpotValuePtr>>;

class BSpotCache {
 public:
  BSpotCache();

  void LoadRow(const std::string& thirdDid, const std::string& spid, const std::string& rid,
               const std::vector<std::string>& dataRow);

  void UpdateValue(const std::shared_ptr<SpotValue>& boardInfo,
                   const std::shared_ptr<std::vector<SpotValue>>& spotValues);

 private:
  // third设备ID-同设备的一组测点值
  ThirdDeviceProxyMap m_thirdDeviceSpots;
  // local设备resourceID-同设备的一组测点值
  std::unordered_map<std::string_view, Rid2SpotData> m_localDeviceSpots;
  std::shared_mutex m_mtx;
};

}  // namespace xboard
}  // namespace xbrother