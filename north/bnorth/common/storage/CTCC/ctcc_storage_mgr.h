
#pragma once

#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "../b_storage.h"
#include "../b_storage_factory.h"
#include "../b_storage_mgr.h"
namespace xbrother {
namespace xboard {
class CTCCStorageMgr : public StorageMgr {
 public:
  CTCCStorageMgr(const std::string &dbCfgPath, const std::string &fileCfgPath, const string &SUID);
  ~CTCCStorageMgr();

  int Init() override;

  IBStorage *CreateStorage(const std::string &rule) override;
  int UpdateFilePath() override;

  int UpdateSUID(const std::string &SUID) override;

  std::string GetHistoryDataPath() override;
};

}  // namespace xboard
}  // namespace xbrother