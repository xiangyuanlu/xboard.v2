#pragma once

#include "resource_index.h"

#include "resource_define.h"
#include "src/common_util.h"

namespace xbrother {
namespace xboard {

bool ResourceIndex::Load(const std::string& indexFilePath) {
  nlohmann::json headerIndex;
  if (!bnorth_util::ParseJsonFile(indexFilePath, headerIndex)) return false;
  const auto& deviceIt = headerIndex.find(ResourceLabel::DEVICE);
  const auto& spotStoredIt = headerIndex.find(ResourceLabel::SPOT_STORED);
  const auto& spotTempIt = headerIndex.find(ResourceLabel::SPOT_TEMP);
  if (deviceIt == headerIndex.end() || spotStoredIt == headerIndex.end() || spotTempIt == headerIndex.end())
    return false;

  int index = 0;
  for (auto& [key, value] : deviceIt->items()) {
    m_sourceIndex.emplace(key, value);
    m_deviceIndex.emplace(key, index);
    index++;
  }
  index = 0;
  for (auto& [key, value] : spotStoredIt->items()) {
    m_sourceIndex.emplace(key, value);
    m_spotStoredIndex.emplace(key, index);
    index++;
  }
  index = 0;
  for (auto& [key, value] : spotTempIt->items()) {
    m_sourceIndex.emplace(key, value);
    m_spotTempIndex.emplace(key, index);
    index++;
  }
  return true;
}

const std::unordered_map<std::string, int>& ResourceIndex::GetSourceIndexs() const { return m_sourceIndex; }

const std::unordered_map<std::string, int>& ResourceIndex::GetDeviceIndexs() const { return m_deviceIndex; }

const std::unordered_map<std::string, int>& ResourceIndex::GetSpotStoredIndexs() const { return m_spotStoredIndex; }

const std::unordered_map<std::string, int>& ResourceIndex::GetSpotTempIndexs() const { return m_spotTempIndex; }

}  // namespace xboard
}  // namespace xbrother