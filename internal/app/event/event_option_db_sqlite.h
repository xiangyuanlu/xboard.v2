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

  int GetAllEvent(
      /*std::map<std::string, EventInfo> &events*/ std::deque<EventInfo>
          &events) override;

  int UpdateEvent(const std::string &id, const EventInfo &event) override;

  int DeleteEvent(const std::string &id) override;

  int BatchOperation() override;

  int EventConfirm(const EventConfirmReq *request) override;

  int AutoConfirm(const std::string &ruleId) override;

  int SetMaxStorage(int maxCount) override;

 private:
  int CacheToDatabase();
  int DatabaseToCache();
  int ExpirationCleanup();

 private:
  sqlite3 *m_db{NULL};  // Sqlite数据库
  sqlite3_stmt *m_stmtGet{NULL};
  sqlite3_stmt *m_stmtUpdate{NULL};
  sqlite3_stmt *m_stmtDel{NULL};
  sqlite3_stmt *m_stmtInsert{NULL};
  int m_maxEvent{10000};
};

}  // namespace xboard
}  // namespace xbrother
