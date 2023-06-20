#include "b_storage_db_sqlite.h"

#include <iostream>
#include <nlohmann/json.hpp>
#include <sstream>

#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

StorageOptionDBSqlite::StorageOptionDBSqlite()
    : m_db(NULL), m_stmtGet(NULL), m_stmtUpdate(NULL), m_stmtDel(NULL), m_stmtInsert(NULL), m_stmtSelect(NULL) {}

StorageOptionDBSqlite::~StorageOptionDBSqlite() {
  //关闭数据库
  if (m_stmtGet) sqlite3_finalize(m_stmtGet);
  if (m_stmtUpdate) sqlite3_finalize(m_stmtUpdate);
  if (m_stmtDel) sqlite3_finalize(m_stmtDel);
  if (m_stmtInsert) sqlite3_finalize(m_stmtInsert);
  if (m_stmtSelect) sqlite3_finalize(m_stmtSelect);
  if (m_stmtDelAll) sqlite3_finalize(m_stmtDelAll);
  if (m_db) sqlite3_close(m_db);
}

int StorageOptionDBSqlite::Init(const std::string &conf) {
  //打开数据库
  int ret = 0;
  ret = sqlite3_open(conf.c_str(), &m_db);
  if (ret != SQLITE_OK) {
    Error("open sqlite db:{} failed:{}", conf, sqlite3_errmsg(m_db));
    return SQLITE_OPEN_ERROR;
  }
  Info("open sqlite db:{} success", conf);

  //创建表SQL语句
  char *errMsg = 0;
  const char *sql =
      "CREATE TABLE IF NOT EXISTS storage ("
      "reid TEXT PRIMARY KEY  NOT NULL,"
      "rule  	    TEXT    NOT NULL"
      ");";
  //创建存储规则表
  ret = sqlite3_exec(m_db, sql, NULL, 0, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  return SUCCESS_X;
}

bool StorageOptionDBSqlite::RecordFound(const std::string &reid) {
  sqlite3_stmt *stmt;
  std::string strSql = "SELECT *FROM storage WHERE reid = '" + reid + "'";
  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &stmt, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql.c_str());
    if (stmt != NULL) {
      sqlite3_finalize(stmt);
    }
    return false;
  }
  if (sqlite3_step(stmt) == SQLITE_ROW) {
    sqlite3_finalize(stmt);
    return true;
  }
  sqlite3_finalize(stmt);
  return false;
}

int StorageOptionDBSqlite::AddStorage(const std::string &reid, const std::string &rule) {
  if (rule.empty()) return PARAMS_ERROR;

  if (RecordFound(reid)) {
    return UpdateStorage(reid, rule);
  }

  std::stringstream ss;
  ss << "INSERT INTO storage VALUES("
     << "'" << reid << "',"
     << "'" << rule << "');";
  std::string strSql = ss.str();
  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &m_stmtInsert, NULL);
  if (rc != SQLITE_OK) {
    if (m_stmtInsert != NULL) {
      sqlite3_finalize(m_stmtInsert);
      m_stmtInsert = NULL;
    }
    Error("sqlite3_prepare_v2 sql:{} failed.", strSql.c_str());
    return SQLITE_EXEC_ERROR;
  }
  //执行插入语句
  rc = sqlite3_step(m_stmtInsert);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step insert failed:{}", strSql);
    if (m_stmtInsert != NULL) {
      sqlite3_finalize(m_stmtInsert);
    }
    m_stmtInsert = NULL;
    return SQLITE_EXEC_ERROR;
  }
  sqlite3_finalize(m_stmtInsert);
  m_stmtInsert = NULL;
  return SUCCESS_X;
}

int StorageOptionDBSqlite::DelStorage(const std::string &reid) {
  // std::string strSql = "UPDATE rule SET " + strRuleName + "=\"\"" + "WHERE reid ='" + reid + "'";
  std::string strSql = "DELECT storage WHERE reid = '" + reid + "'";
  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &m_stmtDel, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql.c_str());
    if (m_stmtDel != NULL) {
      sqlite3_finalize(m_stmtDel);
    }
    return SQLITE_EXEC_ERROR;
  }
  //执行插入语句
  rc = sqlite3_step(m_stmtDel);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step insert failed:{}", strSql);
    if (m_stmtDel != NULL) {
      sqlite3_finalize(m_stmtDel);
    }
    m_stmtDel = NULL;
    return SQLITE_EXEC_ERROR;
  }
  sqlite3_finalize(m_stmtDel);
  m_stmtDel = NULL;
  return SUCCESS_X;
}

int StorageOptionDBSqlite::UpdateStorage(const std::string &reid, const std::string &rule) {
  if (!RecordFound(reid)) {
    return AddStorage(reid, rule);
  }

  std::string strSql = "UPDATE storage SET rule = '" + rule + "'" + " WHERE reid ='" + reid + "'";
  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &m_stmtUpdate, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql.c_str());
    if (m_stmtUpdate != NULL) {
      sqlite3_finalize(m_stmtUpdate);
    }
    return SQLITE_EXEC_ERROR;
  }
  //执行插入语句
  rc = sqlite3_step(m_stmtUpdate);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step insert failed:{}", strSql);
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

int StorageOptionDBSqlite::GetStorage(const std::string &reid, std::string &rules) {
  std::string strSql = "SELECT *FROM storage WHERE reid = '" + reid + "'";
  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &m_stmtSelect, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql.c_str());
    if (m_stmtSelect != NULL) {
      sqlite3_finalize(m_stmtSelect);
    }
    return SQLITE_EXEC_ERROR;
  }
  while (sqlite3_step(m_stmtSelect) == SQLITE_ROW) {
    // char *id = (char *)sqlite3_column_text(m_stmtSelect, 0);
    char *storage = (char *)sqlite3_column_text(m_stmtSelect, 1);
    if (storage) {
      rules = storage;
      break;
    }
  }
  sqlite3_finalize(m_stmtSelect);
  m_stmtSelect = NULL;
  return SUCCESS_X;
}

int StorageOptionDBSqlite::GetAllStorage(std::unordered_map<std::string, std::string> &allRule) {
  std::string strSql = "SELECT *FROM storage";
  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &m_stmtSelect, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql.c_str());
    if (m_stmtSelect != NULL) {
      sqlite3_finalize(m_stmtSelect);
    }
    return false;
  }

  if (sqlite3_step(m_stmtSelect) == SQLITE_ROW) {
    char *id = (char *)sqlite3_column_text(m_stmtSelect, 0);
    char *storage = (char *)sqlite3_column_text(m_stmtSelect, 1);
    if (id && storage) {
      std::string strRule(storage);
      allRule[std::string(id)] = strRule;
    }
  }
  sqlite3_finalize(m_stmtSelect);
  m_stmtSelect = NULL;
  return SUCCESS_X;
}

int StorageOptionDBSqlite::DelAll() {
  std::string strSql = "DELECT FROM storage";
  int rc = sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &m_stmtSelect, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql.c_str());
    if (m_stmtDelAll != NULL) {
      sqlite3_finalize(m_stmtDelAll);
    }
    return false;
  }

  rc = sqlite3_step(m_stmtDelAll);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step delect all failed:{}", strSql);
    if (m_stmtDelAll != NULL) {
      sqlite3_finalize(m_stmtDelAll);
    }
    m_stmtDelAll = NULL;
    return SQLITE_EXEC_ERROR;
  }
  sqlite3_finalize(m_stmtDelAll);
  m_stmtDelAll = NULL;
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
