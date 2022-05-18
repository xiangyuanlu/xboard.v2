#pragma once

#ifdef CMAKE_INCLUDE_STRA
#include <sqlite3.h>
#else
#include "third_party/sqlite/build/sqlite3.h"
#endif

#include "internal/app/strategy/strategy_info_db.h"

namespace xbrother {
namespace xboard {

class StrategyInfoDBSqlite : public IStrategyInfoDB {
  public:
  StrategyInfoDBSqlite();

  ~StrategyInfoDBSqlite() override;

  int Init(const std::string& conf) override;

  int GetAllStrategy(std::vector<StrategyRecord>& records) override;

  int GetStrategyList(const GetStrategyListReq* request, GetStrategyListResp* response) override;

  int GetStrategyRecord(const StrategyName* request, StrategyRecord* response) override;

  int GetStrategyContent(const StrategyName* request, StrategyContent* response) override;

  int GetStrategyDesc(const StrategyName* request, StrategyDesc* response) override;

  int UpdateStrategyRecord(const StrategyRecord* record) override;

  int UpdateStrategyContent(const StrategyContent* content) override;

  int UpdateStrategyDesc(const StrategyDesc* desc) override;

  int UpdateStrategyStatus(const PostStrategyStatusReq* request) override;

  int DelStrategy(const StrategyNames* request) override;

  private:
  sqlite3* db_;  // Sqlite数据库
  sqlite3_stmt* stmt_get_;
  sqlite3_stmt* stmt_get_list_;
  sqlite3_stmt* stmt_count_;
  sqlite3_stmt* stmt_update_;
  sqlite3_stmt* stmt_del_;
};

}  // namespace xboard
}  // namespace xbrother
