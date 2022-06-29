#pragma once

#include <unordered_map>
#include <vector>

#include "internal/pkg/config/tsdbconf.h"
#include "pkg/boarddef/spot_value.h"

namespace xbrother {
namespace xboard {

class ITsdbEngine {
  public:
  ITsdbEngine() {}

  virtual ~ITsdbEngine() {}

  virtual int Init(const StorageStaticConf *staticConf, const StorageDynamicConf *dynamicConf, const std::string &conf) = 0;

  virtual int Search(std::vector<std::string> &res, uint64_t begin, uint64_t end, std::unordered_map<std::string, std::vector<SpotValue>> &res2values) = 0;

  virtual int Insert(const std::vector<SpotValue> &spotValues) = 0;

  virtual int UpdateTsdbConfig(const StorageDynamicConf *dynamicConf) = 0;
  virtual int GetSpaceUsage(double &usage) = 0;
};

}  // namespace xboard
}  // namespace xbrother
