

#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "spot_value.h"

class SpotValueManager {
 public:
  int AddValue(const SpotValue& val);
  int RemoveValue(const std::string& id);

  int GetValue(const std::vector<std::string>& ids, std::vector<SpotValue>& values);

 private:
  std::unordered_map<std::string, SpotValue> spotValMap;
};