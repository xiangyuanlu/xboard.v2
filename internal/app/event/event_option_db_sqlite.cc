#include "internal/app/event/event_option_db_sqlite.h"

#include <iostream>

#include "configs/config_json.h"
#include "internal/pkg/config/sqliteconf.h"
#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

EventOptionDBSqlite::EventOptionDBSqlite()
    : db_(NULL),
      stmt_get_(NULL),
      stmt_update_(NULL),
      stmt_del_(NULL),
      stmt_insert_(NULL) {}

EventOptionDBSqlite::~EventOptionDBSqlite() {
  //关闭数据库
  if (stmt_get_) sqlite3_finalize(stmt_get_);
  if (stmt_update_) sqlite3_finalize(stmt_update_);
  if (stmt_del_) sqlite3_finalize(stmt_del_);
  if (stmt_insert_) sqlite3_finalize(stmt_insert_);
  if (db_) sqlite3_close(db_);
}

int EventOptionDBSqlite::Init(const std::string &conf) {
  int ret = 0;

  //根据环境配置组合生成agents配置
  std::shared_ptr<SqliteConf> cfg;
  xbrother::EnvVar::GetInstance()->CombineConf<SqliteConf>(conf, sqlite_json,
                                                           cfg);

  //打开数据库
  ret = sqlite3_open(cfg->path.c_str(), &db_);
  if (ret != SQLITE_OK) {
    Error("open sqlite db:{} failed:{}", cfg->path, sqlite3_errmsg(db_));
    return SQLITE_OPEN_ERROR;
  }
  Info("open sqlite db:{} success", cfg->path);

  //创建表SQL语句
  char *errMsg = 0;
  const char *sql =
      "CREATE TABLE IF NOT EXISTS event ("
      "id TEXT PRIMARY KEY  NOT NULL,"
      "eventType  	TEXT    NOT NULL,"
      "eventTime  	TEXT    NOT NULL,"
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
      "deviceType	  TEXT    NOT NULL,"
      "eventName	  TEXT		NOT NULL,"
      "extends		  TEXT    NOT NULL"
      ");";
  //创建数据表
  ret = sqlite3_exec(db_, sql, NULL, 0, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  return SUCCESS_X;
}

int EventOptionDBSqlite::AddEvent(const EventInfo &event) {
  //构造插入语句
  int rc = 0;
  if (stmt_insert_ == NULL) {
    /*std::string strSql =
        "INSERT INTO event "
        "(id,eventType,eventTime,eventStatus,resourceID,systemType,"
        "eventLevel,"
        "category,"
        "subcategory,reason,suggest,labels,processor,location,locationName,"
        "deviceType,eventName,extends) VALUES(";*/

    std::string strSql = "INSERT INTO event VALUES(";
    strSql.append("'");
    strSql.append(event.guid);
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(std::to_string(event.type));
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(std::to_string(event.round_cycle[0].timestamp));
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(std::to_string(event.round_cycle[0].status));
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(event.resource_id);
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(event.system_type);
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(std::to_string(event.level));
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(std::to_string(event.category));
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(std::to_string(event.sub_category));
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(std::to_string(event.produce_reason));
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(event.suggest);
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(event.labels);
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(event.processor);
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(event.resource_info.location);
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(event.resource_info.location_display_name);
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(event.resource_info.device_type);
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append(event.resource_info.name);
    strSql.append("'");
    strSql.append(",");

    strSql.append("'");
    strSql.append("x");
    strSql.append("'");

    strSql.append(");");

    /*+
   event.guid + "," + std::to_string(event.type) + "," +
   std::to_string(event.round_cycle[0].timestamp) + "," +
   std::to_string(event.round_cycle[0].status) + "," + event.resource_id +
   "," + event.system_type + "," + std::to_string(event.level) + "," +
   std::to_string(event.category) + "," +
   std::to_string(event.sub_category) + "," + event.labels + "," +
   event.processor + "," + event.resource_info.location + "," +
   event.resource_info.location_display_name + "," +
   event.resource_info.device_type + "," + event.resource_info.name + "," +
   "";*/

    rc = sqlite3_prepare_v2(db_, strSql.c_str(), strSql.size(), &stmt_insert_,
                            NULL);
    if (rc != SQLITE_OK) {
      if (stmt_insert_ != NULL) {
        sqlite3_finalize(stmt_insert_);
        stmt_insert_ = NULL;
      }
      std::cout << "strSQL:" << strSql << std::endl;
      Error("sqlite3_prepare_v2 sql:{} failed.", strSql.c_str());
      return SQLITE_EXEC_ERROR;
    }
  }

  //执行插入语句
  rc = sqlite3_step(stmt_insert_);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step insert failed");
    if (stmt_insert_ != NULL) {
      sqlite3_finalize(stmt_insert_);
    }
    stmt_insert_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  return SUCCESS_X;
}
int EventOptionDBSqlite::GetAllEvent(std::vector<EventInfo> &events) {
  //构造全量查询语句
  int rc = 0;
  if (stmt_get_ == NULL) {
    std::string sql = "SELECT * FROM event";
    rc = sqlite3_prepare_v2(db_, sql.c_str(), sql.size(), &stmt_get_, NULL);
    if (rc != SQLITE_OK) {
      if (stmt_get_ != NULL) {
        sqlite3_finalize(stmt_get_);
        stmt_get_ = NULL;
      }
      Error("sqlite3_prepare_v2 sql:{} failed.", sql.c_str());
      return SQLITE_EXEC_ERROR;
    }
  }

  //全量查询
  while (sqlite3_step(stmt_get_) == SQLITE_ROW) {
    // char *id = (char *)sqlite3_column_text(stmt_get_, 0);
    // char *payload = (char *)sqlite3_column_text(stmt_get_, 1);
    //是否需要解析
    //  std::cout << "get event:" << payload << std::endl;
  }
  sqlite3_reset(stmt_get_);
  return SUCCESS_X;
}

int EventOptionDBSqlite::UpdateEvent(const std::string &id,
                                     const EventInfo &event) {
  //构建更新语句
  std::string strConfirm1 = std::to_string(Status::Confirm1);
  std::string strSql = "UPDATE event SET eventStatus = ? WHERE id = ?";
  int rc = sqlite3_prepare_v2(db_, strSql.c_str(), strSql.size(), &stmt_update_,
                              NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql.c_str());
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }
  sqlite3_reset(stmt_update_);

  if (sqlite3_bind_text(stmt_update_, 1, strConfirm1.c_str(),
                        strConfirm1.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text id:{} failed", strConfirm1.c_str());
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_text(stmt_update_, 2, id.c_str(), id.size(), NULL) !=
      SQLITE_OK) {
    Error("sqlite3_bind_text optionData:{} failed", id.c_str());
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  //执行更新语句
  rc = sqlite3_step(stmt_update_);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step failed, id:{} strConfirm1:{} rc:{}", id.c_str(),
          strConfirm1.c_str(), rc);
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  stmt_update_ = NULL;
  return SUCCESS_X;
}

int EventOptionDBSqlite::DeleteEvent(const std::string &id) {
  //构造删除语句
  int rc = 0;
  if (stmt_del_ == NULL) {
    std::string sql = "DELETE FROM event WHERE id=?";
    rc = sqlite3_prepare_v2(db_, sql.c_str(), sql.size(), &stmt_del_, NULL);
    if (rc != SQLITE_OK) {
      Error("sqlite3_prepare_v2 sql:{} failed", sql.c_str());
      if (stmt_del_ != NULL) {
        sqlite3_finalize(stmt_del_);
      }
      stmt_del_ = NULL;
      return SQLITE_EXEC_ERROR;
    }
  }

  sqlite3_reset(stmt_del_);
  if (sqlite3_bind_text(stmt_del_, 1, id.c_str(), id.size(), NULL) !=
      SQLITE_OK) {
    Error("sqlite3_bind_text id:{} failed", id.c_str());
    if (stmt_del_ != NULL) {
      sqlite3_finalize(stmt_del_);
    }
    stmt_del_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  //执行删除语句
  rc = sqlite3_step(stmt_del_);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step eventID:{} failed", id.c_str());
    if (stmt_del_ != NULL) {
      sqlite3_finalize(stmt_del_);
    }
    stmt_del_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  Info("Delete eventID:{} success", id);
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
