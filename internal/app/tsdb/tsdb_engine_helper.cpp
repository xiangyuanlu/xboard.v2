#include "internal/app/tsdb/tsdb_engine_helper.h"

#include "internal/app/tsdb/tsdb_engine_leveldb.h"
#include "internal/app/tsdb/tsdb_engine_file.h"
#include "pkg/error/error_code.h"

namespace xbrother {
namespace xboard {

TsdbEngineHelper *TsdbEngineHelper::g_pTsdbEngineHelper = new TsdbEngineHelper;

int TsdbEngineHelper::Init(const StorageStaticConf *staticConf, const StorageDynamicConf *dynamicConf, const TsdbEngineConf *engineconf) {
  //根据需要扩展更多的存储引擎
  if (engineconf->name == "leveldb") {
    tsdbEngine_ = std::make_shared<TsdbEngineLeveldb>();
    //} else if (engineconf->name == "ssdb") {
    //	tsdbEngine_ = std::make_shared<TsdbEngineSsdb>();
    //} else if (engineconf->name == "influxdb") {
    //	tsdbEngine_ = std::make_shared<TsdbEngineInfluxdb>();
  } else if (engineconf->name == "file") {
    tsdbEngine_ = std::make_shared<TsdbEngineFile>();
  } else {
    return PARAMS_ERROR;
  }

  return tsdbEngine_->Init(staticConf, dynamicConf, engineconf->conf);
}

}  // namespace xboard
}  // namespace xbrother
