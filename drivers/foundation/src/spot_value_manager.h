

#pragma once

#include <functional>
#include <list>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "spot_value.h"

using SpotChangedHandler = std::function<void(const SpotValue& brd, const std::vector<SpotValue>& spots)>;
class SpotValueManager {
 public:
  int AddValue(const SpotValue& boardVal, const std::vector<SpotValue>& valList,
               bool isContorl = true);
  int AddSpotChangedHandler(SpotChangedHandler handler);
  int RemoveValue(const std::string& resourceId);

  int GetValue(const std::vector<std::string>& ids, std::vector<SpotValue>& values);

 private:
  SpotChangedHandler spotChangedHandler_;
  std::shared_mutex mtxValMap;
  std::unordered_map<std::string, SpotValue> spotValMap;

 private:
  SpotValueManager();

  ~SpotValueManager();

  SpotValueManager(const SpotValueManager&) = delete;

  SpotValueManager& operator=(const SpotValueManager&) = delete;

 public:
  static SpotValueManager& Instance() {
    static SpotValueManager mgr;
    return mgr;
  }
};