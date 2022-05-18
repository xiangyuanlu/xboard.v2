#pragma once

#ifdef CMAKE_INCLUDE_TSDB
#include <sqlite3.h>
#else
#include "third_party/sqlite/build/sqlite3.h"
#endif

#include "internal/app/tsdb/tsdb_conf_db.h"

namespace xbrother {
namespace xboard {

class TsdbConfDBSqlite : public ITsdbConfDB {
  public:
  TsdbConfDBSqlite();

  ~TsdbConfDBSqlite() override;

  int Init(const std::string &conf) override;

  int UpdateConf(const StorageDynamicConf &dynamicConf) override;

  int GetConf(StorageDynamicConf &dynamicConf) override;

  private:
  sqlite3 *db_;  // Sqlite数据库
  sqlite3_stmt *stmt_get_;
  sqlite3_stmt *stmt_update_;
};

}  // namespace xboard
}  // namespace xbrother
