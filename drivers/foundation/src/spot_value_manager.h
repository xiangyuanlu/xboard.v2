

#pragma once

#include <list>
#include <shared_mutex>
#include <string>
#include <unordered_map>
#include <vector>

#include "spot_value.h"
class SpotValueManager {
 public:
  int AddValue(const SpotValue& boardVal, const std::vector<SpotValue>& valList);
  int RemoveValue(const std::vector<std::string>& ids);

  int GetValue(const std::vector<std::string>& ids, std::vector<SpotValue>& values);

 private:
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