#include "internal/app/event/event_option_db_sqlite.h"

#include "configs/config_json.h"
#include "internal/pkg/config/sqliteconf.h"
#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

EventOptionDBSqlite::EventOptionDBSqlite()
    : db_(NULL), stmt_get_(NULL), stmt_update_(NULL), stmt_del_(NULL) {}

EventOptionDBSqlite::~EventOptionDBSqlite() {
  //关闭数据库
  if (stmt_get_) sqlite3_finalize(stmt_get_);
  if (stmt_update_) sqlite3_finalize(stmt_update_);
  if (stmt_del_) sqlite3_finalize(stmt_del_);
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
      "id INT PRIMARY KEY  		 	NOT NULL,"
      "eventID  		TEXT   			NOT NULL,"
      "eventType  	TEXT        NOT NULL,"
      "eventTime  	TEXT        NOT NULL,"
      "resourceID  	TEXT 			  NOT NULL,"
      "systemType  	TEXT			  NOT NULL,"
      "eventLevel	  INT			    NOT NULL,"
      "category     INT       	NOT NULL,"
      "subcategory  INT 			  NOT NULL,"
      "reason		    TEXT			  NOT NULL,"
      "suggest		  TEXT        NOT NULL,"
      "labels       TEXT			  NOT NULL,"
      "processor    TEXT 			  NOT NULL,"
      "location		  TEXT			  NOT NULL,"
      "locationName TEXT		    NOT NULL,"
      "deviceType	  TEXT    		NOT NULL,"
      "eventName	  TEXT			  NOT NULL,"
      "extends		  TEXT    		NOT NULL"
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

int EventOptionDBSqlite::GetAllEvent(std::vector<EventInfo> &events) {
  return SUCCESS_X;
}

int EventOptionDBSqlite::UpdateEvent(const std::string &id,
                                     const EventInfo &event) {
  return SUCCESS_X;
}

int EventOptionDBSqlite::DeleteEvent(const std::string &id) {
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
