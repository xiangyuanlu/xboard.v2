//资源索引
//存储除了ID之外的索引信息

#pragma once

#include <nlohmann/json.hpp>

namespace xbrother {
namespace xboard {

class SourceIndex {
 public:
  bool Load(const std::string& indexFilePath);

 public:
  std::unordered_map<std::string, int> indexs;  //表格中读取时的索引
  //表格中读取时索引对应的表头名称(为防止中间插入无关列,不使用vector)
  std::unordered_map<int, std::string> names;
  int indexSize;
};

}  // namespace xboard
}  // namespace xbrother