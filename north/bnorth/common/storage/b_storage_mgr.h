
#pragma once

#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "b_storage.h"
#include "b_storage_data_convert.h"
#include "b_storage_factory.h"
#include "src/b_define.h"
namespace xbrother {
namespace xboard {
using StrStorageRuleMap = std::unordered_map<std::string, std::string>;
// using DeviceList = std::vector<std::string>;
class StorageMgr {
 public:
  StorageMgr();
  ~StorageMgr();

  int GetRuleFormDB();
  IBStorage *CreateStorage(const std::string &rule);
  IBStorage *GetStorageHandle(const std::string &strReid);

  int AddStorageRule(const std::string &reId, const std::string &rule);
  int DelStorageRule(const std::string &reId);
  int UpdateStorageRule(const std::string &reId, const std::string &rule);
  int GetStorageRule(const std::string &reId, std::string &rule);
  int GetAllStorageRule(StrStorageRuleMap &allRule);
  int RemoveAllStorageRule();
  int TimerLoop();

  //与上层SC的报文交互
  // int SetStorageRule(const TStorageMap &storageMap);  //设在存储规则
  // int GetStorageRule(const DeviceList &devices, TStorageMap &successStorage, TStorageMap &failStorage);
  // //获取存储规则

 private:
  std::unordered_map<std::string, IBStorage *> m_reid2Storage;  //共济系统的reid对应存储器
  bool m_started;
  std::thread m_timerThread;  // 定时器线程
};

}  // namespace xboard
}  // namespace xbrother