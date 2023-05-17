#pragma once

#include <sqlite3.h>

#include <unordered_map>

#include "b_storage_db.h"

namespace xbrother {
namespace xboard {

class StorageOptionDBSqlite : public IStorageOptionDB {
 public:
  StorageOptionDBSqlite();

  ~StorageOptionDBSqlite();

  int Init(const std::string &conf) override;

  int AddStorage(const std::string &reid, const std::string &rule) override;

  int DelStorage(const std::string &reid) override;

  int UpdateStorage(const std::string &reid, const std::string &rule) override;

  int GetStorage(const std::string &reid, std::string &rules) override;

  int GetAllStorage(std::unordered_map<std::string, std::string> &allRule) override;

  int DelAll() override;

 private:
  bool RecordFound(const std::string &reid);

 private:
  sqlite3 *m_db{NULL};  // Sqlite数据库
  sqlite3_stmt *m_stmtGet{NULL};
  sqlite3_stmt *m_stmtUpdate{NULL};
  sqlite3_stmt *m_stmtDel{NULL};
  sqlite3_stmt *m_stmtInsert{NULL};
  sqlite3_stmt *m_stmtSelect{NULL};
  sqlite3_stmt *m_stmtDelAll{NULL};
};

}  // namespace xboard
}  // namespace xbrother
