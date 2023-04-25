
#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "../foundation/b_define.h"
#include "b_storage.h"
#include "b_storage_factory.h"
namespace xbrother {
namespace xboard {
using TStorageMap = std::unordered_map<std::string, std::vector<TStorageRule>>;  //设备ID对应采集点下的存储规则
using DeviceList = std::vector<std::string>;
using Values = std::vector<DeviceNode>;
class StorageMgr {
 public:
  StorageMgr();
  ~StorageMgr();

  IBStorage *GetStorageHandle(const std::string &strReid);

  //与上层SC的报文交互
  int SetStorageRule(const TStorageMap &storageMap);                                                     //设在存储规则
  int GetStorageRule(const DeviceList &devices, TStorageMap &successStorage, TStorageMap &failStorage);  //获取存储规则

 private:
  // ID转换
  std::string Own2B(const std::string &ownID);
  std::string B2Own(const std::string &bID);

 private:
  std::unordered_map<std::string, IBStorage *> m_reid2Storage;  //自己系统的reid对应存储器
  TStorageMap m_storageRule;                                    // SC下发的存储规则
};

}  // namespace xboard
}  // namespace xbrother