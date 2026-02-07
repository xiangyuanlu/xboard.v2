#include "internal/app/north/north_option_db_sqlite.h"

#include "configs/config_json.h"
#include "internal/pkg/config/sqliteconf.h"
#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "third_party/grpc/third_party/protobuf/src/google/protobuf/util/json_util.h"

using google::protobuf::stringpiece_internal::StringPiece;
using google::protobuf::util::JsonStringToMessage;
using google::protobuf::util::MessageToJsonString;
using google::protobuf::util::Status;

namespace xbrother {
namespace xboard {

NorthOptionDBSqlite::NorthOptionDBSqlite()
    : db_(NULL), stmt_get_(NULL), stmt_update_(NULL), stmt_del_(NULL) {}

NorthOptionDBSqlite::~NorthOptionDBSqlite() {
  //关闭数据库
  if (stmt_get_) sqlite3_finalize(stmt_get_);
  if (stmt_update_) sqlite3_finalize(stmt_update_);
  if (stmt_del_) sqlite3_finalize(stmt_del_);
  if (db_) sqlite3_close(db_);
}

int NorthOptionDBSqlite::Init(const std::string &conf) {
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
      "CREATE TABLE IF NOT EXISTS north ("
      "id		TEXT	NOT NULL, "
      "option	TEXT	DEFAULT '', "
      "PRIMARY KEY (id)"
      ")";

  //创建数据表
  ret = sqlite3_exec(db_, sql, NULL, 0, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  return SUCCESS_X;
}

int NorthOptionDBSqlite::GetAllOption(
    std::unordered_map<std::string, XnorthOption> &options) {
  //构造全量查询语句
  int rc = 0;
  if (stmt_get_ == NULL) {
    std::string sql = "SELECT id,option FROM north";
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
    char *id = (char *)sqlite3_column_text(stmt_get_, 0);
    char *payload = (char *)sqlite3_column_text(stmt_get_, 1);
    //北向代理选项反序列化
    XnorthOption option;
    Status status =
        JsonStringToMessage(StringPiece(payload, strlen(payload)), &option);  // NOSONAR
    if (status.ok()) {
      options.emplace(id, option);
    } else {
      Error("JsonStringToMessage failed:{}", status.ToString());
    }
  }
  sqlite3_reset(stmt_get_);
  return SUCCESS_X;
}

int NorthOptionDBSqlite::UpdateOption(const std::string &id,
                                      const XnorthOption &option) {
  //北向代理选项序列化
  std::string optionData;
  Status status = MessageToJsonString(option, &optionData);
  if (!status.ok()) {
    Error("MessageToJsonString failed:{}", status.ToString());
    return PROTOBUF_SERIAL_ERROR;
  }

  int rc = 0;
  if (stmt_update_ == NULL) {
    std::string sql = "REPLACE INTO north (id,option) VALUES (?,?);";
    rc = sqlite3_prepare_v2(db_, sql.c_str(), sql.size(), &stmt_update_, NULL);
    if (rc != SQLITE_OK) {
      Error("sqlite3_prepare_v2 sql:{} failed", sql.c_str());
      if (stmt_update_ != NULL) {
        sqlite3_finalize(stmt_update_);
      }
      stmt_update_ = NULL;
      return SQLITE_EXEC_ERROR;
    }
  }
  sqlite3_reset(stmt_update_);

  if (sqlite3_bind_text(stmt_update_, 1, id.c_str(), id.size(), NULL) !=
      SQLITE_OK) {
    Error("sqlite3_bind_text id:{} failed", id.c_str());
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_text(stmt_update_, 2, optionData.c_str(), optionData.size(),
                        NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text optionData:{} failed", optionData.c_str());
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  rc = sqlite3_step(stmt_update_);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step failed, id:{} option:{} rc:{}", id.c_str(),
          optionData.c_str(), rc);
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }
  Info("Update id:{} option:{} success", id.c_str(), optionData);
  return SUCCESS_X;
}

int NorthOptionDBSqlite::DeleteOption(const std::string &id) {
  //构造代理选项删除语句
  int rc = 0;
  std::string sql = "DELETE FROM north WHERE id=?";
  if (stmt_del_ == NULL) {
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
  //删除代理选项
  rc = sqlite3_step(stmt_del_);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step optionID:{} failed, rc:{}", id.c_str(), rc);
    if (stmt_del_ != NULL) {
      sqlite3_finalize(stmt_del_);
    }
    stmt_del_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  //检查实际删除的行数，确保真的删除了数据
  int changes = sqlite3_changes(db_);
  if (changes == 0) {
    Error("Delete optionID:{} failed, no rows deleted (id may not exist)", id.c_str());
    return SQLITE_EXEC_ERROR;
  }

  Info("Delete optionID:{} success, deleted {} row(s)", id.c_str(), changes);
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
