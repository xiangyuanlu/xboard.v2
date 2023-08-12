
#pragma once

#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "storage/b_storage.h"
#include "storage/b_storage_factory.h"
#include "storage/b_storage_mgr.h"
namespace xbrother {
namespace xboard {
class HNEPStorageMgr : public StorageMgr {
 public:
  HNEPStorageMgr(const std::string &dbCfgPath, const std::string &fileCfgPath, const string &SUID);
  ~HNEPStorageMgr();

  int Init() override;

  std::shared_ptr<IBStorage> CreateStorage(const std::string &rule) override;
  int UpdateFilePath() override;

  int UpdateSUID(const std::string &SUID) override;

  std::string GetHistoryDataPath() override;

  int SaveEvent(const BaseData &data) override;
};

}  // namespace xboard
}  // namespace xbrother