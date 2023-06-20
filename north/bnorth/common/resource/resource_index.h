//资源索引
//存储除了ID之外的索引信息

#pragma once

#include <nlohmann/json.hpp>

namespace xbrother {
namespace xboard {

class ResourceIndex {
 public:
  bool Load(const std::string& indexFilePath);

  const std::unordered_map<std::string, int>& GetSourceIndexs() const;

  const std::unordered_map<int, std::string>& GetSourceNames() const;

  const std::unordered_map<std::string, int>& GetDeviceIndexs() const;

  const std::unordered_map<std::string, int>& GetSpotStoredIndexs() const;

  const std::unordered_map<std::string, int>& GetSpotTempIndexs() const;

 private:
  std::unordered_map<std::string, int> m_sourceIndex;  //表格中读取时的索引
  //表格中读取时索引对应的表头名称(为防止中间插入无关列,不使用vector)
  std::unordered_map<int, std::string> m_sourceNames;
  std::unordered_map<std::string, int> m_deviceIndex;      //需要存储的设备数据的数组索引
  std::unordered_map<std::string, int> m_spotStoredIndex;  //需要存储的测点数据的数组索引
  std::unordered_map<std::string, int> m_spotTempIndex;    //临时使用的测点数据的数组索引
};

}  // namespace xboard
}  // namespace xbrother