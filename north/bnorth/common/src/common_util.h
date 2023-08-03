
#pragma once

#include <algorithm>
#include <nlohmann/json.hpp>
#include <set>

namespace xbrother {

namespace bnorth_util {
std::string GetParentID(const std::string& sourceID);

bool ParseJsonFile(const std::string& filePath, nlohmann::json& result);

bool ParseJsonFile(const std::string& filePath, std::string& result);

bool SaveJsonFile(const std::string& filePath, const std::string& content);

std::string Trim(const std::string& str);

//去除字符串左边的0,如果全为0则返回0
std::string TrimLeftZero(const std::string& str);

//格式化字符串为formatSize大小,不足时往左边补0
std::string PaddingLeftZeros(const std::string& str, std::size_t formatSize);

std::string GetTFCard();

// vector,set等容器转化成string
template <typename T>
std::string ContainerDump(const T& tContainer) {
  std::string result;
  for (auto tValue : tContainer) {
    result += tValue;
    result.push_back(';');
  }
  return result;
}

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