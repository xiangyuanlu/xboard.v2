#pragma once

#ifdef CMAKE_INCLUDE_NORTH
#include <sqlite3.h>
#else
#include "third_party/sqlite/build/sqlite3.h"
#endif

#include "internal/app/event/event_option_db.h"
namespace xbrother {
namespace xboard {

class EventOptionDBSqlite : public IEventOptionDB {
 public:
  EventOptionDBSqlite();

  ~EventOptionDBSqlite();

  int Init(const std::string &conf) override;

  int AddEvent(const EventInfo &event) override;

  int GetAllEvent(std::vector<EventInfo> &events) override;

  int UpdateEvent(const std::string &id, const EventInfo &event) override;

  int DeleteEvent(const std::string &id) override;

 private:
  sqlite3 *db_;  // Sqlite数据库
  sqlite3_stmt *stmt_get_;
  sqlite3_stmt *stmt_update_;
  sqlite3_stmt *stmt_del_;
  sqlite3_stmt *stmt_insert_;
};

}  // namespace xboard
}  // namespace xbrother
