#pragma once

#ifdef CMAKE_INCLUDE_NORTH
#include <sqlite3.h>
#else
#include "third_party/sqlite/build/sqlite3.h"
#endif
#include <map>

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

  int GetAllRule(std::map<std::string, std::string> &allRule);

 private:
  sqlite3 *m_db{NULL};  // Sqlite数据库
  sqlite3_stmt *m_stmtGet{NULL};
  sqlite3_stmt *m_stmtUpdate{NULL};
  sqlite3_stmt *m_stmtDel{NULL};
  sqlite3_stmt *m_stmtInsert{NULL};
  sqlite3_stmt *m_stmtSelect{NULL};
};

}  // namespace xboard
}  // namespace xbrother
