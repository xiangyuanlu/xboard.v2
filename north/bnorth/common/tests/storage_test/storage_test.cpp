#include "../../storage/b_storage_mgr.h"

using namespace xbrother::xboard;

int main() {
  StorageMgr storageMgr;
  TStorageMap storageMap;
  std::vector<TStorageRule> vecRule;
  TStorageRule rule;
  rule.tsignalID.ID = "01";
  rule.tsignalID.signalNum = 1;
  rule.type = EnumType::AI;
  rule.absoluteVal = 5;
  rule.relatuveVal = 0;
  rule.storageInterval = 0;
  vecRule.push_back(rule);
  storageMap["001"] = vecRule;
  storageMgr.SetStorageRule(storageMap);

  //获取
  DeviceList devices;
  TStorageMap successStorage;
  TStorageMap failStorage;
  storageMgr.GetStorageRule(devices, successStorage, failStorage);

  //获取
  auto handle = storageMgr.GetStorageHandle("001");
  if (handle != nullptr)
    handle->Init();

  return 0;
}