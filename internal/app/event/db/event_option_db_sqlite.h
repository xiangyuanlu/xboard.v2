#pragma once

#ifdef CMAKE_INCLUDE_NORTH
#include <sqlite3.h>
#else
#include "third_party/sqlite/build/sqlite3.h"
#endif
#include <atomic>

#include "internal/app/event/db/event_option_db.h"
using internal::pkg::proto::event::SelectCondition;

namespace xbrother {
namespace xboard {

class EventOptionDBSqlite : public IEventOptionDB {
 public:
  EventOptionDBSqlite();

  ~EventOptionDBSqlite();

  int Init(const std::string &path) override;

  int AddEvent(const EventInfo &event) override;

  int BatchAddEvent(const std::vector<EventInfo> &events) override;

  int RecoverEvent(const EventInfo &event) override;

  int UpdateEvent(const std::string &id, const EventInfo &event) override;

  int DeleteEvent(const std::string &id) override;

  int BatchRecoveEvent(const std::vector<EventInfo> &events) override;

  int EventConfirm(const EventConfirmReq *request) override;

  int AutoConfirm(const std::string &ruleId) override;

  int SetMaxStorage(int maxCount) override;

  int ExportEvent(const EventExportReq *request, std::vector<EventInfo> &events) override;

  int GetEvent(const EventInfoReq *request, EventInfoResp *response) override;

  int GetEventCount() override;

 private:
  int CacheToDatabase();
  int DatabaseToCache();
  int ExpirationCleanup(int rowID);
  std::string GetConditionStr(const SelectCondition &condition);
  int DBToEventInfo(sqlite3_stmt *stmt, EventInfo &eventInfo);
  int CheckMaxEvent();
  int LoadCurrentEventMsg();
  int CreateEventTable();
  std::string MakeVauleStr(const EventInfo &event);
  std::string MakeUpdateStr(const EventInfo &event);
  int BatchAdd(const std::vector<EventInfo> &events);
  int BatchRecove(const std::vector<EventInfo> &events);
  int PrivateGetEvent(const EventInfoReq *request, EventInfoResp *response);

 private:
  sqlite3 *m_db{NULL};  // Sqlite数据库
  sqlite3_stmt *m_stmtGet{NULL};
  sqlite3_stmt *m_stmtUpdate{NULL};
  sqlite3_stmt *m_stmtDel{NULL};
  sqlite3_stmt *m_stmtInsert{NULL};
  sqlite3_stmt *m_stmtSelect{NULL};
  sqlite3_stmt *m_stmtExpCleanup{NULL};
  int m_maxEvent{10000};
  int m_bufferAllowance;  // 1.2m_maxEvent
  std::mutex m_dbMtx;

  //缓存数据库信息，减少CPU占用:

  std::atomic<int> m_demRowID;     //分界rowid，当前最小rowID+0.2m_maxEvent
  std::atomic<int> m_currentSize;  //当前存储的告警条数
};

}  // namespace xboard
}  // namespace xbrother
