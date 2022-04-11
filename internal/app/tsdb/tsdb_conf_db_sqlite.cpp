#include "internal/app/tsdb/tsdb_conf_db_sqlite.h"

#include "configs/config_json.h"
#include "internal/pkg/config/sqliteconf.h"
#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

TsdbConfDBSqlite::TsdbConfDBSqlite() : db_(NULL), stmt_get_(NULL), stmt_update_(NULL) {}

TsdbConfDBSqlite::~TsdbConfDBSqlite() {
  //关闭数据库
  if (stmt_get_) sqlite3_finalize(stmt_get_);
  if (stmt_update_) sqlite3_finalize(stmt_update_);
  if (db_) sqlite3_close(db_);
}

int TsdbConfDBSqlite::Init(const std::string &conf) {
  int ret = 0;

  //根据环境配置组合生成agents配置
  std::shared_ptr<SqliteConf> cfg;
  xbrother::EnvVar::GetInstance()->CombineConf<SqliteConf>(conf, sqlite_json, cfg);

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
      "CREATE TABLE IF NOT EXISTS tsdb ("
      "id		TEXT	NOT NULL, "
      "conf		TEXT	DEFAULT '', "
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

int TsdbConfDBSqlite::UpdateConf(const StorageDynamicConf &dynamicConf) {
  // TSDB配置序列化
  std::string conf = xpack::json::encode(dynamicConf);

  int rc = 0;
  if (stmt_update_ == NULL) {
    std::string sql = "REPLACE INTO tsdb (id,conf) VALUES ('tsdb_config',?);";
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

  if (sqlite3_bind_text(stmt_update_, 1, conf.c_str(), conf.size(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text tsdb conf:{} failed", conf.c_str());
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  rc = sqlite3_step(stmt_update_);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step failed, tsdb conf:{} rc:{}", conf.c_str(), rc);
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }
  Info("Update tsdb conf:{}  success", conf.c_str());
  return SUCCESS_X;
}

int TsdbConfDBSqlite::GetConf(StorageDynamicConf &dynamicConf) {
  int rc = 0;
  if (stmt_get_ == NULL) {
    std::string sql = "SELECT conf FROM tsdb WHERE id='tsdb_config' LIMIT 1";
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
    std::string res = (char *)sqlite3_column_text(stmt_get_, 0);
    sqlite3_reset(stmt_get_);
    if (res.empty()) return NOT_EXIST_ERROR;
    xpack::json::decode(res, dynamicConf);
    return SUCCESS_X;
  }

  return NOT_EXIST_ERROR;
}

// int TsdbConfDBSqlite::UpdateConf(const StorageDynamicConf &dynamicConf) {
//   // TSDB配置序列化
//   std::string conf = xpack::json::encode(dynamicConf);

//   //构造TSDB配置更新语句
//   char sql[256] = {0};
//   snprintf(sql, sizeof(sql),
//            "REPLACE INTO tsdb "
//            "(id,conf) "
//            "VALUES ('tsdb_config','%s')",
//            conf.c_str());

//   //设置TSDB配置数据库
//   char *errMsg = 0;
//   int ret = sqlite3_exec(db_, sql, NULL, 0, &errMsg);
//   if (ret != SQLITE_OK) {
//     Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
//     sqlite3_free(errMsg);
//     return SQLITE_EXEC_ERROR;
//   }

//   Info("update tsdb conf:{} success", conf);
//   return SUCCESS_X;
// }

// int TsdbConfDBSqlite::GetConf(StorageDynamicConf &dynamicConf) {
//   //构造查询语句，TSDB配置数据库最多只有一条数据
//   char sql[256] = {0};
//   snprintf(sql, sizeof(sql),
//            "SELECT conf "
//            "FROM tsdb WHERE id='tsdb_config' LIMIT 1");

//   // TSDB配置查询
//   std::string res;
//   char *errMsg = 0;
//   int ret = sqlite3_exec(
//       db_, sql,
//       [](void *data, int argc, char **argv, char **columnName) -> int {
//         if (argc == 1) {
//           std::string *res = (std::string *)data;
//           *res = argv[0];

//           return 0;
//         } else {
//           Error("sql output column size:{} is wrong", argc);
//           return -1;
//         }
//       },
//       (void *)(&res), &errMsg);
//   if (ret != SQLITE_OK) {
//     Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
//     sqlite3_free(errMsg);
//     return SQLITE_EXEC_ERROR;
//   }

//   // TSDB配置反序列化
//   if (res.empty()) return NOT_EXIST_ERROR;
//   xpack::json::decode(res, dynamicConf);
//   return SUCCESS_X;
// }

}  // namespace xboard
}  // namespace xbrother
