#include <spot_value_manager.h>

#include <cstring>
SpotValueManager::SpotValueManager() {}

SpotValueManager::~SpotValueManager() {}

int SpotValueManager::AddValue(const SpotValue& boardVal,
                               const std::vector<SpotValue>& valList,
                               bool isContorl) {
  // if (valList.size() < 1) return 0;
  if (spotChangedHandler_ != nullptr && isContorl) {
    spotChangedHandler_(boardVal, valList);
  }
  std::unique_lock<std::shared_mutex> lock(mtxValMap);

  for (auto& sv : valList) {
    spotValMap[sv.resource_id] = sv;
  }
  spotValMap[boardVal.resource_id] = boardVal;

  return 0;
}

int SpotValueManager::AddSpotChangedHandler(SpotChangedHandler handler) {
  spotChangedHandler_ = handler;

  return 0;
}
int SpotValueManager::RemoveValue(const std::string& resourceId) {
  std::unique_lock<std::shared_mutex> lock(mtxValMap);

  for (auto it = spotValMap.begin(); it != spotValMap.end();) {
    if (std::strncmp(it->first.c_str(), resourceId.c_str(), resourceId.size()) == 0) {
      it = spotValMap.erase(it);
    } else {
      ++it;
    }
  }
  return 0;
}

int SpotValueManager::GetValue(const std::vector<std::string>& ids, std::vector<SpotValue>& values) {
  std::shared_lock<std::shared_mutex> lock(mtxValMap);
  values.clear();
  for (const auto& id : ids) {
    if (auto kv = spotValMap.find(id); kv != spotValMap.end()) {
      values.push_back(kv->second);
    }
  }

  return 0;
}