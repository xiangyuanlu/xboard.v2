// 只维护使用的测点，使用本地系统编码
#pragma once
#include <functional>
#include <shared_mutex>

#include "pkg/boarddef/spot_value.h"

namespace xbrother {
namespace xboard {

using Rid2SpotData = std::unordered_map<std::string_view, std::shared_ptr<SpotValue>>;

// using ValueUpdateCallback = std::function<void(const std::string_view&, const SpotProxy<SpotValuePtr>&)>;

class SpotCache {
  friend class ResourceMgr;

 public:
  std::shared_ptr<SpotValue> SetSpot(const std::string_view& resourceID);

  void UpdateValue(const std::shared_ptr<SpotValue>& boardInfo,
                   const std::shared_ptr<std::vector<SpotValue>>& spotValues);

  void Clear();

 private:
  // local设备resourceID-同设备的一组测点值
  std::unordered_map<std::string_view, Rid2SpotData> m_localDeviceSpots;
  std::shared_mutex m_mtx;
};

}  // namespace xboard
}  // namespace xbrother