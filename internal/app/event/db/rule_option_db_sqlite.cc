#include "internal/app/event/db/rule_option_db_sqlite.h"

#include <iostream>
#include <nlohmann/json.hpp>
#include <sstream>

#include "configs/config_json.h"
#include "internal/app/event/assembly_info.h"
#include "internal/app/event/event_app.h"
#include "internal/pkg/config/sqliteconf.h"
#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {
namespace xboard {

RuleOptionDBSqlite::RuleOptionDBSqlite()
    : m_db(NULL),
      m_stmtGet(NULL),
      m_stmtUpdate(NULL),
      m_stmtDel(NULL),
      m_stmtInsert(NULL),
      m_stmtSelect(NULL) {}

RuleOptionDBSqlite::~RuleOptionDBSqlite() {
  //关闭数据库
  if (m_stmtGet) sqlite3_finalize(m_stmtGet);
  if (m_stmtUpdate) sqlite3_finalize(m_stmtUpdate);
  if (m_stmtDel) sqlite3_finalize(m_stmtDel);
  if (m_stmtInsert) sqlite3_finalize(m_stmtInsert);
  if (m_stmtSelect) sqlite3_finalize(m_stmtSelect);
  if (m_db) sqlite3_close(m_db);
}

int RuleOptionDBSqlite::Init(const std::string &conf) {
  int ret = 0;

  //根据环境配置组合生成agents配置
  std::shared_ptr<SqliteConf> cfg;
  xbrother::EnvVar::GetInstance()->CombineConf<SqliteConf>(conf, sqlite_json,
                                                           cfg);

  //打开数据库
  ret = sqlite3_open(cfg->path.c_str(), &m_db);
  if (ret != SQLITE_OK) {
    Error("open sqlite db:{} failed:{}", cfg->path, sqlite3_errmsg(m_db));
    return SQLITE_OPEN_ERROR;
  }
  Info("open sqlite db:{} success", cfg->path);

  //创建表SQL语句
  char *errMsg = 0;
  const char *sql =
      "CREATE TABLE IF NOT EXISTS rule ("
      "reid TEXT PRIMARY KEY  NOT NULL,"
      "filterRule  	    TEXT    NOT NULL,"
      "compressRule  	TEXT    NOT NULL,"
      "alarmRule  	TEXT    NOT NULL"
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

int RuleOptionDBSqlite::AddRule(const string &reid, const std::string &rule, const std::string &type) {
  if (rule.empty())
    return PARAMS_ERROR;
  //没找到新增一条记录
  if (!RecordFound(reid)) {
    InsertNewRule(reid, rule, type);
    return SUCCESS_X;
  }
  //找到了就更新对应的规则字段内容,
  // 1.如果旧的规则为空则直接整体替换
  std::string oldRule;
  GetRule(reid, oldRule, type);
  if (oldRule.empty()) {
    UpdateRule(reid, rule, type);
    return SUCCESS_X;
  }

  // 找到了就更新对应的规则字段内容,
  // 2.如果旧的规则不为空则解析旧规则根据ruleid来更新
  std::vector<JSRule> vecOldRules, vecCurRules, vecNewRules;
  RuleFormatConversion::Str2MultipleObj(oldRule, vecOldRules);
  RuleFormatConversion::Str2MultipleObj(rule, vecCurRules);
  for (auto &curRule : vecCurRules) {
    bool found{false};
    for (auto &oldRule : vecOldRules) {
      if (oldRule.id == curRule.id) {
        vecNewRules.push_back(curRule);
        found = true;
        break;
      }
    }
    if (!found) {
      vecNewRules.push_back(curRule);
    }
  }

  std::string strRules = RuleFormatConversion::MultipleObj2Str(vecNewRules);
  UpdateRule(reid, strRules, type);
  return SUCCESS_X;
}

int RuleOptionDBSqlite::InsertNewRule(const string &reid, const std::string &rule, const std::string &type) {
  std::string filterRule, compressRule, alarmRule;
  if (type == "filter") {
    filterRule = rule;
  } else if (type == "compress") {
    compressRule = rule;
  } else if (type == "alarm") {
    alarmRule = rule;
  }
  // std::string strSql = std::format("INSERT INTO rule VALUES({},{},{})", filterRule, compressRule, alarmRule);
  std::stringstream ss;
  ss << "INSERT INTO rule VALUES("
     << "'" << reid << "',"
     << "'" << filterRule << "',"
     << "'" << compressRule << "',"
     << "'" << alarmRule << "');";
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

int RuleOptionDBSqlite::DelRule(const string &reid, const std::string &type) {
  std::string strRuleName;
  if (type == "filterRule") {
    strRuleName = "filter";
  } else if (type == "compress") {
    strRuleName = "compressRule";
  } else if (type == "alarm") {
    strRuleName = "alarmRule";
  }
  std::string strSql = "UPDATE rule SET " + strRuleName + "=\"\"" + "WHERE reid ='" + reid + "'";
  int rc =
      sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &m_stmtDel, NULL);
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

int RuleOptionDBSqlite::UpdateRule(const string &reid, const std::string &rule, const std::string &type) {
  std::string strRuleName;
  if (type == "filter") {
    strRuleName = "filterRule";
  } else if (type == "compress") {
    strRuleName = "compressRule";
  } else if (type == "alarm") {
    strRuleName = "alarmRule";
  }
  std::string strSql = "UPDATE rule SET " + strRuleName + "='" + rule + "'" + " WHERE reid ='" + reid + "'";
  int rc =
      sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &m_stmtUpdate, NULL);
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

int RuleOptionDBSqlite::GetRule(const string &reid, std::string &rules, const std::string &type) {
  std::string strSql = "SELECT *FROM rule WHERE reid = '" + reid + "'";
  int rc =
      sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &m_stmtSelect, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql.c_str());
    if (m_stmtSelect != NULL) {
      sqlite3_finalize(m_stmtSelect);
    }
    return SQLITE_EXEC_ERROR;
  }
  // char *id, *filterRule, *compressRule, *alarmRule;
  while (sqlite3_step(m_stmtSelect) == SQLITE_ROW) {
    char *id = (char *)sqlite3_column_text(m_stmtSelect, 0);
    char *filterRule = (char *)sqlite3_column_text(m_stmtSelect, 1);
    char *compressRule = (char *)sqlite3_column_text(m_stmtSelect, 2);
    char *alarmRule = (char *)sqlite3_column_text(m_stmtSelect, 3);
    if (type == "filter" && filterRule) {
      rules = filterRule;
    } else if (type == "compress" && compressRule) {
      rules = compressRule;
    } else if (type == "alarm" && alarmRule) {
      rules = alarmRule;
    }
    // std::cout << "id:" << id << std::endl;
    // std::cout << "filterRule:" << filterRule << std::endl;
    // std::cout << "compressRule:" << compressRule << std::endl;
    // std::cout << "alarmRule:" << alarmRule << std::endl;
    break;
  }
  sqlite3_finalize(m_stmtSelect);
  m_stmtSelect = NULL;
  return SUCCESS_X;
}

bool RuleOptionDBSqlite::RecordFound(const string &reid) {
  sqlite3_stmt *stmt;
  std::string strSql = "SELECT *FROM rule WHERE reid = '" + reid + "'";
  int rc =
      sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &stmt, NULL);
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

/*int RuleOptionDBSqlite::Json2Obj(const std::string &jsRule, std::vector<JSRule> &vecRules) {
  nlohmann::json vecRuleJs = nlohmann::json::parse(jsRule);
  if (vecRuleJs.is_discarded()) {
    return FORMAT_ERROR;
  }
  for (auto &ruleJs : vecRuleJs.items()) {
    JSRule objRule;
    if (ruleJs.value().contains("name")) {
      objRule.id = ruleJs.value()["id"].get<std::string>();
    }
    if (ruleJs.value().contains("display_name")) {
      objRule.name = ruleJs.value()["display_name"].get<std::string>();
    }
    if (ruleJs.value().contains("type")) {
      objRule.type = ruleJs.value()["type"].get<std::string>();
    }
    if (ruleJs.value().contains("payload")) {
      objRule.payload = ruleJs.value()["payload"].get<std::string>();
    }
    if (ruleJs.value().contains("sources")) {
      objRule.sources = ruleJs.value()["sources"].get<std::string>();
    }
    if (ruleJs.value().contains("createTime")) {
      objRule.createTime = ruleJs.value()["createTime"].get<int64_t>();
    }
    if (ruleJs.value().contains("updateTime")) {
      objRule.updateTime = ruleJs.value()["updateTime"].get<int64_t>();
    }
    if (ruleJs.value().contains("deleteTime")) {
      objRule.deleteTime = ruleJs.value()["deleteTime"].get<int64_t>();
    }

    vecRules.push_back(objRule);
  }
  return SUCCESS_X;
}*/

/*std::string RuleOptionDBSqlite::Obj2Json(const std::vector<JSRule> &vecRule) {
  std::string strRuleJs;
  nlohmann::json vecRuleJs = nlohmann::json::array();
  for (const auto &rule : vecRule) {
    nlohmann::json ruleJs;
    ruleJs = {
        {"id", rule.name},
        {"type", rule.type},
        {"payload", rule.payload},
        {"name", rule.displayName},
        {"createTime", rule.createTime},
        {"updateTime", rule.updateTime},
        {"deleteTime", rule.deleteTime},
        {"sources", "xbrother"}};
    vecRuleJs.push_back(ruleJs);
  }
  strRuleJs = vecRuleJs.dump();
  return strRuleJs;
}*/

int RuleOptionDBSqlite::GetAllRule(std::map<std::string, SrtRule> &allRule) {
  std::string strSql = "SELECT *FROM rule";
  int rc =
      sqlite3_prepare_v2(m_db, strSql.c_str(), strSql.size(), &m_stmtSelect, NULL);
  if (rc != SQLITE_OK) {
    Error("sqlite3_prepare_v2 sql:{} failed", strSql.c_str());
    if (m_stmtSelect != NULL) {
      sqlite3_finalize(m_stmtSelect);
    }
    return false;
  }

  if (sqlite3_step(m_stmtSelect) == SQLITE_ROW) {
    SrtRule strRule;
    char *id = (char *)sqlite3_column_text(m_stmtSelect, 0);
    char *filterRule = (char *)sqlite3_column_text(m_stmtSelect, 1);
    char *compressRule = (char *)sqlite3_column_text(m_stmtSelect, 2);
    char *alarmRule = (char *)sqlite3_column_text(m_stmtSelect, 3);
    if (filterRule) {
      strRule.strFilter = filterRule;
    }
    if (compressRule) {
      strRule.strCompress = compressRule;
    }
    if (alarmRule) {
      strRule.strAlarm = alarmRule;
    }
    allRule[std::string(id)] = strRule;
  }
  sqlite3_finalize(m_stmtSelect);
  m_stmtSelect = NULL;
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
