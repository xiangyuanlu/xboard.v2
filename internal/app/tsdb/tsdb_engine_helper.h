#pragma once

#include <memory>

#include "internal/app/tsdb/tsdb_engine.h"
#include "internal/pkg/config/tsdbconf.h"

namespace xbrother {
namespace xboard {

class TsdbEngineHelper {
  public:
  TsdbEngineHelper() : tsdbEngine_(nullptr) {}

  ~TsdbEngineHelper() {}

  static TsdbEngineHelper *GetInstance() { return g_pTsdbEngineHelper; }

  //根据参数初始化TSDB存储引擎
  int Init(const StorageStaticConf *staticConf, const StorageDynamicConf *dynamicConf, const TsdbEngineConf *engineconf);

  //获取存储引擎
  const std::shared_ptr<ITsdbEngine> &GetTsdbEngine() const { return tsdbEngine_; }

  private:
  static TsdbEngineHelper *g_pTsdbEngineHelper;  // helper单例
  std::shared_ptr<ITsdbEngine> tsdbEngine_;      // TSDB存储引擎
};

}  // namespace xboard
}  // namespace xbrother
