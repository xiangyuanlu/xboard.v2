#include "internal/app/north/north_option_db_helper.h"

#include "internal/app/north/north_option_db_file.h"
#include "internal/app/north/north_option_db_mdbx.h"
#include "internal/app/north/north_option_db_sqlite.h"
#include "pkg/error/error_code.h"

namespace xbrother {
namespace xboard {

NorthOptionDBHelper *NorthOptionDBHelper::g_pNorthOptionDBHelper = new NorthOptionDBHelper;

int NorthOptionDBHelper::Init(const OptionDBConf *dbConf) {
  optionDB2_ = nullptr;
  //根据需要扩展更多的存储引擎
  if (dbConf->name == "sqlite") {
    optionDB_ = std::make_shared<NorthOptionDBSqlite>();
  } else if (dbConf->name == "file") {
    optionDB_ = std::make_shared<NorthOptionDBFile>();
    optionDB2_ = std::make_shared<NorthOptionDBSqlite>();
    optionDB2_->Init("/home/xbrother/app/xboard.v2/config/sqlite.json");
  } else {
    return PARAMS_ERROR;
  }
  return optionDB_->Init(dbConf->conf);
}

}  // namespace xboard
}  // namespace xbrother
