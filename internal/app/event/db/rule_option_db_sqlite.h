#pragma once

#ifdef CMAKE_INCLUDE_NORTH
#include <sqlite3.h>
#else
#include "third_party/sqlite/build/sqlite3.h"
#endif

#include "internal/app/event/db/rule_option_db.h"
#include "internal/app/event/event_struct.h"

namespace xbrother {
namespace xboard {

class RuleOptionDBSqlite : public IRuleOptionDB {
 public:
  RuleOptionDBSqlite();

  ~RuleOptionDBSqlite();

  int Init(const std::string &path) override;

  int AddRule(const string &reid, const std::string &rule, const std::string &type) override;

  int DelRule(const string &reid, const std::string &type) override;

  int UpdateRule(const string &reid, const std::string &rule, const std::string &type) override;

  int GetRule(const string &reid, std::string &rules, const std::string &type) override;

  int GetAllRule(std::map<std::string, SrtRule> &allRule) override;

 private:
  int InsertNewRule(const string &reid, const std::string &rule, const std::string &type);
  bool RecordFound(const string &reid);
  // int Json2Obj(const std::string &jsRule, std::vector<JSRule> &vecRules);
  // std::string Obj2Json(const std::vector<JSRule> &vecRule);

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
