#include "internal/app/event/db/event_option_db_sqlite.h"

#include <iostream>

#include "configs/config_json.h"
#include "internal/app/event/event_app.h"
#include "internal/pkg/config/sqliteconf.h"
#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

EventOptionDBSqlite::EventOptionDBSqlite()
    : m_db(NULL),
      m_stmtGet(NULL),
      m_stmtUpdate(NULL),
      m_stmtDel(NULL),
      m_stmtInsert(NULL),
      m_stmtSelect(NULL),
      m_stmtExpCleanup(NULL),
      m_maxEvent(10000),
      m_bufferAllowance(12000),
      m_demRowID(0),
      m_currentSize(0) {}

EventOptionDBSqlite::~EventOptionDBSqlite() {
  //关闭数据库
  if (m_stmtGet) sqlite3_finalize(m_stmtGet);
  if (m_stmtUpdate) sqlite3_finalize(m_stmtUpdate);
  if (m_stmtDel) sqlite3_finalize(m_stmtDel);
  if (m_stmtInsert) sqlite3_finalize(m_stmtInsert);
  if (m_stmtSelect) sqlite3_finalize(m_stmtSelect);
  if (m_stmtExpCleanup) sqlite3_finalize(m_stmtExpCleanup);
  if (m_db) sqlite3_close(m_db);
}

int EventOptionDBSqlite::Init(const std::string &path) {
  int ret = 0;
  //打开或创建数据库
  ret = sqlite3_open(path.c_str(), &m_db);
  if (ret != SQLITE_OK) {
    Error("open sqlite db:{} failed:{}", path, sqlite3_errmsg(m_db));
    return SQLITE_OPEN_ERROR;
  }
  Info("open sqlite db:{} success", path);

  CreateEventTable();
  //加载当前数据统计信息
  LoadCurrentEventMsg();

  return SUCCESS_X;
}

int EventOptionDBSqlite::CreateEventTable() {
  //创建表SQL语句
  char *errMsg = 0;
  const char *sql =
      "CREATE TABLE IF NOT EXISTS event ("
      "id TEXT PRIMARY KEY  NOT NULL,"
      "ruleId  	    TEXT    NOT NULL,"
      "eventType  	TEXT    NOT NULL,"
      "eventName	  TEXT		NOT NULL,"
      "createTime  	TEXT    NOT NULL,"
      "recoverTime  TEXT    NOT NULL,"
      "confrimTime  TEXT    NOT NULL,"
      "eventStatus  TEXT    NOT NULL,"
      "resourceID  	TEXT 		NOT NULL,"
      "systemType  	TEXT		NOT NULL,"
      "eventLevel	  TEXT	  NOT NULL,"
      "category     TEXT   	NOT NULL,"
      "subcategory  TEXT    NOT NULL,"
      "reason		    TEXT		NOT NULL,"
      "suggest		  TEXT    NOT NULL,"
      "labels       TEXT	  NOT NULL,"
      "processor    TEXT 	  NOT NULL,"
      "location		  TEXT		NOT NULL,"
      "locationName TEXT		NOT NULL,"
      "deviceID	  TEXT    NOT NULL,"
      "monitor      TEXT		NOT NULL,"
      "snapshot     TEXT		NOT NULL,"
      "threshold    TEXT		NOT NULL,"
      "description  TEXT		NOT NULL,"
      "confrimDes		TEXT    NOT NULL,"
      "number		    INTEGER    NOT NULL,"
      "extends		TEXT    NOT NULL"
      ");";
  //创建事件表
  int ret = sqlite3_exec(m_db, sql, NULL, 0, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }
  return SUCCESS_X;
}

std::string EventOptionDBSqlite::MakeVauleStr(const EventInfo &event) {
  // std::string strSql = "INSERT INTO event VALUES(";
  std::string strValue;
  strValue.append("(");
  auto appendStr = [&strValue](const std::string &str) -> std::string {
    strValue.append("'");
    strValue.append(str);
    strValue.append("'");
    strValue.append(",");
    return strValue;
  };

  auto appendNum = [&strValue](int num) -> std::string {
    strValue.append(std::to_string(num));
    strValue.append(",");
    return strValue;
  };

  appendStr(event.guid);
  appendStr(event.ruleId);
  appendNum(int(event.type));
  appendStr(event.resourceInfo.name);
  appendNum(int(event.state.createtime));
  appendNum(int(event.state.recovetime));
  appendNum(int(event.state.confrimtime));
  appendNum(int(event.state.status));
  appendStr(event.resourceId);
  appendStr(event.systemType);
  appendNum(int(event.level));
  appendNum(int(event.category));
  appendNum(int(event.subCategory));
  appendNum(int(event.produceReason));
  appendStr(event.suggest);
  appendStr(event.labels);
  appendStr(event.state.processor);
  appendStr(event.resourceInfo.location);
  appendStr(event.resourceInfo.locationDisplayName);
  appendStr(event.resourceInfo.deviceID);
  appendStr(event.resourceInfo.monitor);
  appendStr(event.state.snapshot);
  appendStr(event.state.threshold);
  appendStr(event.description);
  appendStr(event.state.description);
  appendNum(atoi(event.number.c_str()));
  appendStr(event.extends);
  strValue.pop_back();
  strValue.append(")");
  return strValue;
}

int EventOptionDBSqlite::BatchAddEvent(const std::vector<EventInfo> &events) {
  if (m_maxEvent <= 0 || events.empty()) return SUCCESS_X;
  // // BEGIN
  // // for INSERT
  // // COMMIT
  // char *errMsg = 0;
  // int ret = sqlite3_exec(m_db, "BEGIN", NULL, 0, &errMsg);
  // if (ret != SQLITE_OK) {
  //   Error("BatchAddEvent BEGIN Error");
  //   sqlite3_free(errMsg);
  //   return SQLITE_EXEC_ERROR;
  // }
  // for (auto &event : events) {
  //   /*std::string strSql = "INSERT INTO event VALUES";
  //   auto strVaule = MakeVauleStr(event);
  //   strSql += strVaule;
  //   ret = sqlite3_exec(m_db, strSql.c_str(), NULL, 0, &errMsg);
  //   if (ret != SQLITE_OK) {
  //     Error("Insert error:{}", strSql);
  //     sqlite3_free(errMsg);
  //   }*/
  //   AddEvent(event);
  // }

  // ret = sqlite3_exec(m_db, "COMMIT", NULL, 0, &errMsg);
  // if (ret != SQLITE_OK) {
  //   Error("BatchAddEvent COMMIT Error");
  //   sqlite3_free(errMsg);
  //   return SQLITE_EXEC_ERROR;
  // }
  // CheckMaxEvent();

  BatchAdd(events);

  return SUCCESS_X;
}

int EventOptionDBSqlite::BatchRecoveEvent(const std::vector<EventInfo> &events) {
  if (m_maxEvent <= 0 || events.empty()) return SUCCESS_X;
  // // BEGIN
  // // for UPDATE
  // // COMMIT
  // char *errMsg = 0;
  // int ret = sqlite3_exec(m_db, "BEGIN;", NULL, 0, &errMsg);
  // if (ret != SQLITE_OK) {
  //   Error("BatchRecove BEGIN Error");
  //   sqlite3_free(errMsg);
  //   return SQLITE_EXEC_ERROR;
  // }
  // for (auto &event : events) {
  //   // // std::string strSql = "UPDATE event SET recoverTime =  ?, eventStatus = ? WHERE id = ?";
  //   // std::string strRecoverTime = std::to_string(event.state.recovetime);
  //   // std::string strStatus = std::to_string(Status::Recover);
  //   // char szSql[1024];
  //   // snprintf(szSql, 1024, "UPDATE event SET recoverTime = '%s', eventStatus = '%s' WHERE id = '%s'",
  //   strRecoverTime,
  //   //          strStatus, event.guid);

  //   // ret = sqlite3_exec(m_db, szSql, NULL, 0, &errMsg);
  //   // if (ret != SQLITE_OK) {
  //   //   Error("Insert error:{}", szSql);
  //   //   sqlite3_free(errMsg);
  //   // }
  //   RecoverEvent(event);
  // }

  // ret = sqlite3_exec(m_db, "COMMIT;", NULL, 0, &errMsg);
  // if (ret != SQLITE_OK) {
  //   Error("BatchRecove COMMIT Error");
  //   sqlite3_free(errMsg);
  //   return SQLITE_EXEC_ERROR;
  // }
  BatchRecove(events);
  return SUCCESS_X;
}

int EventOptionDBSqlite::BatchRecove(const std::vector<EventInfo> &events) {
  //构建更新语句
  // std::string strSql = "UPDATE event SET recoverTime = ? , eventStatus = ? WHERE id = ?";
  // auto recoverTime = std::time(nullptr);
  // std::string strRecoverTime = std::to_string(std::time(nullptr));
  // std::string strStatus = std::to_string(Status::Recover);
  // std::string strSql = "UPDATE event SET recoverTime = ";
  // strSql += "'" + strRecoverTime + "'";
  // strSql += ", eventStatus = ";
  // strSql += "'" + strStatus + "'";
  // strSql += " WHERE ";
  // std::string strIds;
  // for (auto &event : events) {
  //   std::string strId;
  //   strId += "id = ";
  //   strId += "'" + event.guid + "'";
  //   strId += " OR ";
  //   strIds += strId;
  // }
  // if (strIds.size() >= 4 && strIds.substr(strIds.size() - 4) == " OR ") {
  //   strIds.erase(strIds.size() - 4);
  // }
  // strSql += strIds;

  std::string strSql;
  // strSql += "BEGIN;";
  for (auto &event : events) {
    strSql += MakeUpdateStr(event);
  }
  // strSql += "COMMIT;";

  sqlite3_stmt *stmtRecove{NULL};
  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &stmtRecove, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed,errorNo:{}", strSql, rc);
    if (stmtRecove != NULL) {
      sqlite3_finalize(stmtRecove);
    }
    stmtRecove = NULL;
    return SQLITE_EXEC_ERROR;
  }

  //执行更新语句
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    rc = sqlite3_step(stmtRecove);
  }

  if (rc != SQLITE_DONE) {
    Error("BatchRecove sqlite3_step failed errorNo:{}", rc);
    if (stmtRecove != NULL) {
      sqlite3_finalize(stmtRecove);
    }
    stmtRecove = NULL;
    return SQLITE_EXEC_ERROR;
  }

  sqlite3_finalize(stmtRecove);
  stmtRecove = NULL;
  return SUCCESS_X;
}

std::string EventOptionDBSqlite::MakeUpdateStr(const EventInfo &event) {
  std::string strRecoverTime = std::to_string(event.state.recovetime);
  std::string strStatus = std::to_string(Status::Recover);
  std::string strSql = "UPDATE event SET recoverTime = ";
  strSql += "'" + strRecoverTime + "'";
  strSql += ", eventStatus = ";
  strSql += "'" + strStatus + "'";
  strSql += " WHERE id = ";
  strSql += "'" + event.guid + "'";
  strSql += ";";

  return strSql;
}

int EventOptionDBSqlite::BatchAdd(const std::vector<EventInfo> &events) {
  if (events.empty()) return SUCCESS_X;
  std::string strSql = "INSERT INTO event VALUES";
  for (auto &event : events) {
    std::string strData = MakeVauleStr(event);
    strData.append(",");
    strSql += strData;
  }
  strSql.pop_back();
  strSql.append(";");

  int rc = 0;
  if (m_stmtInsert == NULL) {
    rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &m_stmtInsert, NULL);
    if (rc != SQLITE_OK) {
      if (m_stmtInsert != NULL) {
        sqlite3_finalize(m_stmtInsert);
        m_stmtInsert = NULL;
      }
      Error("sqlite3_prepare_v2 sql:{} failed errorNo:{}", strSql, rc);
      return SQLITE_EXEC_ERROR;
    }
  }

  //执行插入语句
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    rc = sqlite3_step(m_stmtInsert);
  }

  if (rc != SQLITE_DONE) {
    Error("sqlite3_step insert failed:{},errorNo:{}", strSql, rc);
    sqlite3_finalize(m_stmtInsert);
    m_stmtInsert = NULL;
    return SQLITE_EXEC_ERROR;
  }
  sqlite3_finalize(m_stmtInsert);
  m_stmtInsert = NULL;
  m_currentSize += events.size();

  CheckMaxEvent();
  return SUCCESS_X;
}

int EventOptionDBSqlite::AddEvent(const EventInfo &event) {
  if (m_maxEvent <= 0) return SUCCESS_X;

  std::string strSql = "INSERT INTO event VALUES";
  strSql += MakeVauleStr(event);
  strSql.append(";");

  int rc = 0;
  if (m_stmtInsert == NULL) {
    rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &m_stmtInsert, NULL);
    if (rc != SQLITE_OK) {
      if (m_stmtInsert != NULL) {
        sqlite3_finalize(m_stmtInsert);
        m_stmtInsert = NULL;
      }
      Error("sqlite3_prepare_v2 sql:{} failed,errorNo:{}", strSql, rc);
      return SQLITE_EXEC_ERROR;
    }
  }

  //执行插入语句
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    rc = sqlite3_step(m_stmtInsert);
  }

  if (rc != SQLITE_DONE) {
    Error("sqlite3_step insert failed:{},errorNo:{}", strSql, rc);
    if (m_stmtInsert != NULL) {
      sqlite3_finalize(m_stmtInsert);
    }
    m_stmtInsert = NULL;
    return SQLITE_EXEC_ERROR;
  }
  sqlite3_finalize(m_stmtInsert);
  m_stmtInsert = NULL;
  m_currentSize++;
  // CheckMaxEvent();
  return SUCCESS_X;
}

int EventOptionDBSqlite::RecoverEvent(const EventInfo &event) {
  if (event.guid.empty()) return PARAMS_ERROR;
  //构建更新语句
  // auto recoverTime = std::time(nullptr);
  std::string strRecoverTime = std::to_string(event.state.recovetime);
  std::string strStatus = std::to_string(Status::Recover);
  std::string strSql = "UPDATE event SET recoverTime = ? , eventStatus = ? WHERE id = ?";
  sqlite3_stmt *stmtRecove{NULL};
  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &stmtRecove, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed,errorNo:{}", strSql, rc);
    if (stmtRecove != NULL) {
      sqlite3_finalize(stmtRecove);
    }
    stmtRecove = NULL;
    return SQLITE_EXEC_ERROR;
  }
  sqlite3_reset(stmtRecove);

  if (sqlite3_bind_text(stmtRecove, 1, strRecoverTime.c_str(), strRecoverTime.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text id:{} failed", strRecoverTime);
    if (stmtRecove != NULL) {
      sqlite3_finalize(stmtRecove);
    }
    stmtRecove = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_text(stmtRecove, 2, strStatus.c_str(), strStatus.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text optionData:{} failed", strStatus);
    if (stmtRecove != NULL) {
      sqlite3_finalize(stmtRecove);
    }
    stmtRecove = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_text(stmtRecove, 3, event.guid.c_str(), event.guid.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text optionData:{} failed", event.guid);
    if (stmtRecove != NULL) {
      sqlite3_finalize(stmtRecove);
    }
    stmtRecove = NULL;
    return SQLITE_EXEC_ERROR;
  }

  //执行更新语句
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    rc = sqlite3_step(stmtRecove);
  }

  if (rc != SQLITE_DONE) {
    Error("sqlite3_step failed, id:{} strRecoverTime:{} rc:{}", event.guid, strRecoverTime, rc);
    if (stmtRecove != NULL) {
      sqlite3_finalize(stmtRecove);
    }
    stmtRecove = NULL;
    return SQLITE_EXEC_ERROR;
  }

  sqlite3_finalize(stmtRecove);
  stmtRecove = NULL;
  return SUCCESS_X;
}

int EventOptionDBSqlite::UpdateEvent(const std::string &id, const EventInfo &event) {
  //构建更新语句
  std::string strConfirm1 = to_string(Status::Confirm1);
  std::string strSql = "UPDATE event SET eventStatus = ? WHERE id = ?";
  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &m_stmtUpdate, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql);
    if (m_stmtUpdate != NULL) {
      sqlite3_finalize(m_stmtUpdate);
    }
    m_stmtUpdate = NULL;
    return SQLITE_EXEC_ERROR;
  }
  sqlite3_reset(m_stmtUpdate);

  if (sqlite3_bind_text(m_stmtUpdate, 1, strConfirm1.c_str(), strConfirm1.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text id:{} failed", strConfirm1);
    if (m_stmtUpdate != NULL) {
      sqlite3_finalize(m_stmtUpdate);
    }
    m_stmtUpdate = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_text(m_stmtUpdate, 2, id.c_str(), id.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text optionData:{} failed", id);
    if (m_stmtUpdate != NULL) {
      sqlite3_finalize(m_stmtUpdate);
    }
    m_stmtUpdate = NULL;
    return SQLITE_EXEC_ERROR;
  }

  //执行更新语句
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    rc = sqlite3_step(m_stmtUpdate);
  }

  if (rc != SQLITE_DONE) {
    Error("sqlite3_step failed, id:{} strConfirm1:{} rc:{}", id, strConfirm1, rc);
    if (m_stmtUpdate != NULL) {
      sqlite3_finalize(m_stmtUpdate);
    }
    m_stmtUpdate = NULL;
    return SQLITE_EXEC_ERROR;
  }

  sqlite3_finalize(m_stmtUpdate);
  m_stmtUpdate = NULL;
  return SUCCESS_X;
}

int EventOptionDBSqlite::DeleteEvent(const std::string &id) {
  //构造删除语句
  int rc = 0;
  if (m_stmtDel == NULL) {
    std::string sql = "DELETE FROM event WHERE id=?";
    rc = sqlite3_prepare_v2(m_db, sql.c_str(), sql.size(), &m_stmtDel, NULL);
    if (rc != SQLITE_OK) {
      Error("sqlite3_prepare_v2 sql:{} failed", sql);
      if (m_stmtDel != NULL) {
        sqlite3_finalize(m_stmtDel);
      }
      m_stmtDel = NULL;
      return SQLITE_EXEC_ERROR;
    }
  }

  sqlite3_reset(m_stmtDel);
  if (sqlite3_bind_text(m_stmtDel, 1, id.c_str(), id.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text id:{} failed", id);
    if (m_stmtDel != NULL) {
      sqlite3_finalize(m_stmtDel);
    }
    m_stmtDel = NULL;
    return SQLITE_EXEC_ERROR;
  }

  //执行删除语句
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    rc = sqlite3_step(m_stmtDel);
  }

  if (rc != SQLITE_DONE) {
    Error("sqlite3_step eventID:{} failed", id);
    if (m_stmtDel != NULL) {
      sqlite3_finalize(m_stmtDel);
    }
    m_stmtDel = NULL;
    return SQLITE_EXEC_ERROR;
  }
  sqlite3_finalize(m_stmtDel);
  m_stmtDel = NULL;
  m_currentSize--;
  // Info("Delete eventID:{} success", id);
  return SUCCESS_X;
}

int EventOptionDBSqlite::CacheToDatabase() { return SUCCESS_X; }

int EventOptionDBSqlite::DatabaseToCache() { return SUCCESS_X; }

//检查数据库存储量是否超过最大数量的20%
int EventOptionDBSqlite::CheckMaxEvent() {
  if (m_currentSize > m_bufferAllowance) {
    if (SUCCESS_X == ExpirationCleanup(m_demRowID)) {
      int exceededSize = 0.2 * m_maxEvent;
      m_currentSize -= exceededSize;
      m_demRowID += exceededSize;
    }
  }
  return SUCCESS_X;
}

//加载当前告警数量和最小的rowid
int EventOptionDBSqlite::LoadCurrentEventMsg() {
  std::string strSelect = "SELECT min(rowid),max(rowid) FROM event";
  int rc = 0;
  if (m_stmtSelect == NULL) {
    rc = sqlite3_prepare_v2(m_db, strSelect.c_str(), strSelect.size(), &m_stmtSelect, NULL);
    if (rc != SQLITE_OK) {
      Error("sqlite3_prepare_v2 sql:{} failed,errorNo:{}", strSelect, rc);
      sqlite3_finalize(m_stmtSelect);
      m_stmtSelect = NULL;
      return SQLITE_EXEC_ERROR;
    }
  } else {
    sqlite3_reset(m_stmtSelect);
  }
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    rc = sqlite3_step(m_stmtSelect);
  }

  if (rc != SQLITE_ROW) {
    Error("sqlite3_step LoadCurrentEventMsg:{} failed,errorNo:{}", strSelect, rc);
    sqlite3_finalize(m_stmtDel);
    m_stmtDel = NULL;
    return SQLITE_EXEC_ERROR;
  }

  char *bottomRow = (char *)sqlite3_column_text(m_stmtSelect, 0);
  char *topRow = (char *)sqlite3_column_text(m_stmtSelect, 1);
  if (bottomRow && topRow) {
    int bottomIndex = std::atoi(bottomRow);
    m_demRowID = bottomIndex + 0.2 * m_maxEvent;
    m_currentSize = std::atoi(topRow) - bottomIndex + 1;
  }

  // std::cout << "m_demRowID:" << m_demRowID.load() << ",m_currentSize:" << m_currentSize.load() << std::endl;
  sqlite3_finalize(m_stmtSelect);
  m_stmtSelect = NULL;
  return SUCCESS_X;
}

//删除旧的告警（直接删除行号小于20%位置的所有告警）
int EventOptionDBSqlite::ExpirationCleanup(int rowID) {
  // sqlite3_stmt *stmtExpCleanup{NULL};
  //保留旧的事件
  //  std::string strCleanup =
  //      "DELETE FROM event WHERE (SELECT count(id) FROM event) > ? AND id IN "
  //      "(SELECT id FROM event ORDER BY createTime LIMIT (SELECT count(id)
  //      FROM " "event) OFFSET ?);";
  //保留最新的事件
  std::string strCleanup = "DELETE FROM event WHERE rowid<" + std::to_string(rowID);
  int rc = 0;
  if (m_stmtExpCleanup == NULL) {
    rc = sqlite3_prepare_v2(m_db, strCleanup.c_str(), strCleanup.size(), &m_stmtExpCleanup, NULL);
    if (rc != SQLITE_OK) {
      Error("sqlite3_prepare_v2 sql:{} failed,errorNo:{}", strCleanup, rc);
      sqlite3_finalize(m_stmtExpCleanup);
      m_stmtExpCleanup = NULL;
      return SQLITE_EXEC_ERROR;
    }
  } else {
    sqlite3_reset(m_stmtExpCleanup);
  }
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    rc = sqlite3_step(m_stmtExpCleanup);
  }

  if (rc != SQLITE_DONE) {
    Error("sqlite3_step failed:{},errorNo:{}", strCleanup, rc);
    sqlite3_finalize(m_stmtExpCleanup);
    m_stmtExpCleanup = NULL;
    return SQLITE_EXEC_ERROR;
  }
  sqlite3_finalize(m_stmtExpCleanup);
  m_stmtExpCleanup = NULL;

  return SUCCESS_X;
}

int EventOptionDBSqlite::EventConfirm(const EventConfirmReq *request) {
  std::string eventId = request->event_id();
  std::string comStatus = request->confirm_status();
  std::string comPreson = request->confirm_preson();
  std::string comDes = request->confirm_des();
  std::string comTime = std::to_string(time(0));
  if (eventId.empty()) return PARAMS_ERROR;

  std::string strSql =
      "UPDATE event SET confrimTime = ?,eventStatus = ?,processor = "
      "?,confrimDes = ? WHERE eventId = ?";
  sqlite3_stmt *stmtAuto{NULL};

  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &stmtAuto, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed,errorNo:{}", strSql, rc);
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }

  sqlite3_reset(stmtAuto);
  if (sqlite3_bind_text(stmtAuto, 1, comTime.c_str(), comTime.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text run enable failed");
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_text(stmtAuto, 2, comStatus.c_str(), comStatus.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text run enable failed");
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_text(stmtAuto, 3, comPreson.c_str(), comPreson.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text run enable failed");
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_text(stmtAuto, 4, comDes.c_str(), comDes.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text run enable failed");
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_text(stmtAuto, 5, eventId.c_str(), eventId.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text run enable failed");
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    rc = sqlite3_step(stmtAuto);
  }

  if (rc != SQLITE_DONE) {
    Error("sqlite3_step failed,errorNo:{}", rc);
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }
  sqlite3_finalize(stmtAuto);
  stmtAuto = NULL;
  Info("EventConfirm:{} success", eventId);
  return SUCCESS_X;
}

int EventOptionDBSqlite::AutoConfirm(const std::string &ruleId) {
  std::string comStatus = std::to_string(Status::Confirm1);
  std::string comPreson = "系统";
  std::string comDes = "系统自动确认";
  std::string comTime = std::to_string(time(0));
  std::string strSql =
      "UPDATE event SET confrimTime = ?,eventStatus = ?,processor = "
      "?,confrimDes = ? WHERE ruleId = ?";
  sqlite3_stmt *stmtAuto{NULL};

  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &stmtAuto, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql);
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }

  sqlite3_reset(stmtAuto);
  if (sqlite3_bind_text(stmtAuto, 1, comTime.c_str(), comTime.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text run enable failed");
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_text(stmtAuto, 2, comStatus.c_str(), comStatus.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text run enable failed");
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_text(stmtAuto, 3, comPreson.c_str(), comPreson.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text run enable failed");
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_text(stmtAuto, 4, comDes.c_str(), comDes.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text run enable failed");
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_text(stmtAuto, 5, ruleId.c_str(), ruleId.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text run enable failed");
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    rc = sqlite3_step(stmtAuto);
  }
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step failed");
    if (stmtAuto != NULL) {
      sqlite3_finalize(stmtAuto);
    }
    stmtAuto = NULL;
    return SQLITE_EXEC_ERROR;
  }
  sqlite3_finalize(stmtAuto);
  stmtAuto = NULL;
  Info("AutoConfirm rule:{} success", ruleId);
  return SUCCESS_X;
}

std::string EventOptionDBSqlite::GetConditionStr(const SelectCondition &condition) {
  std::string strCondition;
  std::string strLevel, strType, strTime, strLocal;
  auto selectLocal = condition.select_local();
  double startTime = condition.start_time();
  double endTime = condition.end_time();
  auto selectLevel = condition.select_level();
  auto selectType = condition.select_type();
  strCondition.append("WHERE ");
  std::string strAnd = "";

  if (!selectLevel.empty()) {
    strLevel.append("(");
    for (auto &level : selectLevel) {
      strLevel.append("eventLevel = " + to_string(level) + " OR ");
    }
    strLevel = strLevel.substr(0, strLevel.size() - 4);
    strLevel.append(")");
    strCondition.append(strLevel);
    strAnd = " AND ";
  }

  if (!selectType.empty()) {
    strType.append("(");
    for (auto &type : selectType) {
      type -= 1;
      strType.append("eventType = " + to_string(type) + " OR ");
    }
    strType = strType.substr(0, strType.size() - 4);
    strType.append(")");
    strCondition.append(strAnd);
    strCondition.append(strType);
    strAnd = " AND ";
  }

  if (!selectLocal.empty()) {
    strLocal.append("(");
    for (auto &local : selectLocal) {
      strLocal.append("deviceID = ");
      strLocal.append("'");
      strLocal.append(local);
      strLocal.append("'");
      strLocal.append(" OR ");
    }
    strLocal = strLocal.substr(0, strLocal.size() - 4);
    strLocal.append(")");
    strCondition.append(strAnd);
    strCondition.append(strLocal);
    strAnd = " AND ";
  }

  if (startTime != 0 && endTime != 0) {
    strTime.append("(");
    strTime.append("createTime >= " + std::to_string(startTime));
    strTime.append(" AND ");
    strTime.append("createTime <= " + std::to_string(endTime));
    strTime.append(")");
    strCondition.append(strAnd);
    strCondition.append(strTime);
  }
  if (strCondition.size() <= string("WHRER ").size()) {
    strCondition.clear();
  }
  return strCondition;
}
int EventOptionDBSqlite::GetEvent(const EventInfoReq *request, EventInfoResp *response) {
  /*int num = request->number();
  int size = request->size();
  int total = 0;
  int count = 0;
  int index = 0;
  int startIndex = (num - 1) * size;
  std::string strWhere = GetConditionStr(request->select_condition());
  std::string strSql = "SELECT * FROM event " + strWhere + "ORDER BY createTime";
  sqlite3_stmt *stmtGet{NULL};
  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &stmtGet, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql);
    if (stmtGet != NULL) {
      sqlite3_finalize(stmtGet);
    }
    return SQLITE_EXEC_ERROR;
  }
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    while (sqlite3_step(stmtGet) == SQLITE_ROW) {
      if (++total > m_maxEvent) break;
      if (startIndex >= ++index) continue;
      if (++count > size) continue;
      EventInfo eventInfo;
      DBToEventInfo(stmtGet, eventInfo);
      auto desc = response->add_events();
      EventApp::GetInstance()->EventInfoToPB(eventInfo, desc);
    }
  }

  total = std::min(total, m_maxEvent);
  response->set_total(total);
  sqlite3_finalize(stmtGet);
  stmtGet = NULL;
  return SUCCESS_X;*/
  return PrivateGetEvent(request, response);
}

int EventOptionDBSqlite::PrivateGetEvent(const EventInfoReq *request, EventInfoResp *response) {
  int num = request->number();
  int size = request->size();
  if (num < 1 || size < 0) return PARAMS_ERROR;
  int total = 0;
  int count = 0;
  int offset = (num - 1) * size;
  std::string strWhere = GetConditionStr(request->select_condition());
  std::string strSql = "SELECT * FROM event " + strWhere + "LIMIT ? OFFSET ?";
  sqlite3_stmt *stmtGet{NULL};
  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &stmtGet, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql);
    if (stmtGet != NULL) {
      sqlite3_finalize(stmtGet);
    }
    return SQLITE_EXEC_ERROR;
  }
  rc = sqlite3_bind_int(stmtGet, 1, size);
  if (rc != SQLITE_OK) {
    Error("sqlite3_bind_int failed,errorNo:{}", rc);
    if (stmtGet != NULL) {
      sqlite3_finalize(stmtGet);
    }
    stmtGet = NULL;
    return SQLITE_EXEC_ERROR;
  }
  rc = sqlite3_bind_int(stmtGet, 2, offset);
  if (rc != SQLITE_OK) {
    Error("sqlite3_bind_int failed,errorNo:{}", rc);
    if (stmtGet != NULL) {
      sqlite3_finalize(stmtGet);
    }
    stmtGet = NULL;
    return SQLITE_EXEC_ERROR;
  }
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    while (sqlite3_step(stmtGet) == SQLITE_ROW) {
      if (++total > m_maxEvent) break;
      if (++count > size) continue;
      EventInfo eventInfo;
      DBToEventInfo(stmtGet, eventInfo);
      auto desc = response->add_events();
      EventApp::GetInstance()->EventInfoToPB(eventInfo, desc);
    }
    // total = std::max(total, m_currentSize.load());
    // total = std::min(total, m_maxEvent);
  }
  sqlite3_finalize(stmtGet);
  stmtGet = NULL;

  sqlite3_stmt *stmtCount{NULL};
  if (stmtCount == NULL) {
    std::string sql = "SELECT count(id) from event " + strWhere;
    rc = sqlite3_prepare_v2(m_db, sql.c_str(), sql.size(), &stmtCount, NULL);
    if (rc != SQLITE_OK) {
      if (stmtCount != NULL) {
        sqlite3_finalize(stmtCount);
        stmtCount = NULL;
      }
      Error("sqlite3_prepare_v2 sql:{} failed.", sql.c_str());
      return SQLITE_EXEC_ERROR;
    }
  }
  sqlite3_reset(stmtCount);

  while (sqlite3_step(stmtCount) == SQLITE_ROW) {
    char *count_char = (char *)sqlite3_column_text(stmtCount, 0);
    int count_get = std::atoi(count_char);
    total = std::max(total, count_get);
    total = std::min(total, m_maxEvent);
    break;
  }

  response->set_total(total);
  sqlite3_finalize(stmtCount);
  stmtCount = NULL;
  return SUCCESS_X;
}

int EventOptionDBSqlite::DBToEventInfo(sqlite3_stmt *stmt, EventInfo &event) {
  char *id = (char *)sqlite3_column_text(stmt, 0);
  char *ruleID = (char *)sqlite3_column_text(stmt, 1);
  char *eventType = (char *)sqlite3_column_text(stmt, 2);
  char *eventName = (char *)sqlite3_column_text(stmt, 3);
  char *createTime = (char *)sqlite3_column_text(stmt, 4);
  char *recoveTime = (char *)sqlite3_column_text(stmt, 5);
  char *confrimTime = (char *)sqlite3_column_text(stmt, 6);
  char *status = (char *)sqlite3_column_text(stmt, 7);
  char *resourceID = (char *)sqlite3_column_text(stmt, 8);
  char *systemType = (char *)sqlite3_column_text(stmt, 9);
  char *eventLevel = (char *)sqlite3_column_text(stmt, 10);
  char *category = (char *)sqlite3_column_text(stmt, 11);
  char *subcategory = (char *)sqlite3_column_text(stmt, 12);
  char *reason = (char *)sqlite3_column_text(stmt, 13);
  char *suggest = (char *)sqlite3_column_text(stmt, 14);
  char *labels = (char *)sqlite3_column_text(stmt, 15);
  char *processor = (char *)sqlite3_column_text(stmt, 16);
  char *location = (char *)sqlite3_column_text(stmt, 17);
  char *locationName = (char *)sqlite3_column_text(stmt, 18);
  char *deviceType = (char *)sqlite3_column_text(stmt, 19);
  char *monitor = (char *)sqlite3_column_text(stmt, 20);
  char *snapshot = (char *)sqlite3_column_text(stmt, 21);
  char *threshold = (char *)sqlite3_column_text(stmt, 22);
  char *description = (char *)sqlite3_column_text(stmt, 23);
  char *confrimDes = (char *)sqlite3_column_text(stmt, 24);
  char *number = (char *)sqlite3_column_text(stmt, 25);
  char *extends = (char *)sqlite3_column_text(stmt, 26);
  if (id) event.guid = id;
  if (ruleID) event.ruleId = ruleID;
  if (eventType) event.type = Type(atoi(eventType));
  if (eventName) event.resourceInfo.name = eventName;
  if (createTime) event.state.createtime = atof(createTime);
  if (recoveTime) event.state.recovetime = atof(recoveTime);
  if (confrimTime) event.state.confrimtime = atof(confrimTime);
  if (status) event.state.status = Status(atoi(status));
  if (processor) event.state.processor = processor;
  if (snapshot) event.state.snapshot = snapshot;
  if (threshold) event.state.threshold = threshold;
  if (resourceID) event.resourceId = resourceID;
  if (systemType) event.systemType = systemType;
  if (eventLevel) event.level = Level(atoi(eventLevel));
  if (category) event.category = Category(atoi(category));
  if (subcategory) event.subCategory = SubCategory(atoi(subcategory));
  if (reason) event.produceReason = ProduceReason(atoi(reason));
  if (suggest) event.suggest = suggest;
  if (labels) event.labels = labels;
  if (location) event.resourceInfo.location = location;
  if (locationName) event.resourceInfo.locationDisplayName = locationName;
  if (deviceType) event.resourceInfo.deviceID = deviceType;
  if (monitor) event.resourceInfo.monitor = monitor;
  if (eventName) event.resourceInfo.name = eventName;
  if (description) event.description = description;
  if (confrimDes) event.state.description = confrimDes;
  if (number) event.number = number;
  if (extends) event.extends = extends;
  return SUCCESS_X;
}

int EventOptionDBSqlite::ExportEvent(const EventExportReq *request, std::vector<EventInfo> &events) {
  std::string strWhere;
  std::string strSql = "SELECT * FROM event ";
  if (!request->id_list().empty()) {
    strWhere.append("WHERE (");
    for (auto id : request->id_list()) {
      strWhere.append("id = ");
      strWhere.append("'");
      strWhere.append(id);
      strWhere.append("'");
      strWhere.append(" OR ");
    }
    strWhere = strWhere.substr(0, strWhere.size() - 4);
    strWhere.append(")");
  } else {
    strWhere = GetConditionStr(request->select_condition());
  }
  strSql += strWhere /*+ "ORDER BY createTime"*/;

  sqlite3_stmt *stmtGet{NULL};
  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &stmtGet, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql);
    if (stmtGet != NULL) {
      sqlite3_finalize(stmtGet);
    }
    return SQLITE_EXEC_ERROR;
  }
  //全量查询
  int total = 0;
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    while (sqlite3_step(stmtGet) == SQLITE_ROW) {
      if (++total > m_maxEvent) break;
      EventInfo event;
      DBToEventInfo(stmtGet, event);

      events.push_back(event);
    }
  }

  sqlite3_finalize(stmtGet);
  stmtGet = NULL;
  return SUCCESS_X;
}

int EventOptionDBSqlite::GetEventCount() {
  int count = 0;
  sqlite3_stmt *stmtSelect{NULL};
  std::string strSelect = "SELECT MAX(number) FROM event";
  int rc = 0;
  if (stmtSelect == NULL) {
    rc = sqlite3_prepare_v2(m_db, strSelect.c_str(), strSelect.size(), &stmtSelect, NULL);
    if (rc != SQLITE_OK) {
      Error("sqlite3_prepare_v2 sql:{} failed", strSelect);
      if (stmtSelect != NULL) {
        sqlite3_finalize(stmtSelect);
        stmtSelect = NULL;
      }
      return SQLITE_EXEC_ERROR;
    }
  }
  {
    std::lock_guard<std::mutex> locker(m_dbMtx);
    while (sqlite3_step(stmtSelect) == SQLITE_ROW) {
      char *countChar = (char *)sqlite3_column_text(stmtSelect, 0);
      if (countChar) count = std::atoi(countChar);
    }
  }

  return count;
}

int EventOptionDBSqlite::SetMaxStorage(int maxEvent) {
  m_maxEvent = maxEvent;
  m_bufferAllowance = 1.2 * m_maxEvent;
  CheckMaxEvent();
  return SUCCESS_X;
}
}  // namespace xboard
}  // namespace xbrother
