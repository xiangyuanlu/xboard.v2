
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
class CTCStorageMgr : public StorageMgr {
 public:
  CTCStorageMgr(const std::string &path, const string &SUID);
  ~CTCStorageMgr();

  int Init();

  IBStorage *CreateStorage(const std::string &rule) override;
  int UpdateFilePath() override;

  int UpdateSUID(const std::string &SUID) override;
};

}  // namespace xboard
}  // namespace xbrother