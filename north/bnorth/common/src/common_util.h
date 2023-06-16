
#pragma once

#include <algorithm>
#include <nlohmann/json.hpp>

namespace xbrother {

namespace bnorth_util {
std::string GetParentID(const std::string& sourceID);

bool ParseJsonFile(const std::string& filePath, nlohmann::json& result);

bool ParseJsonFile(const std::string& filePath, std::string& result);

bool SaveJsonFile(const std::string& filePath, const std::string& content);

std::string Trim(const std::string& str);

std::string GetTFCard();

template <typename T>
T* GetOrAddTarget(std::vector<T>& targetContainer, const T& targetData) {
  auto it = std::find(targetContainer.begin(), targetContainer.end(), targetData);
  if (it != targetContainer.end()) {
    return &(*it);
  }
  targetContainer.emplace_back(targetData);
  return &(*(targetContainer.end() - 1));
}

}  // namespace bnorth_util

}  // namespace xbrother