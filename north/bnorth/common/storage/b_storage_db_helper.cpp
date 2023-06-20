#include "b_storage_db_helper.h"

#include <fstream>
#include <nlohmann/json.hpp>

#include "b_storage_db_sqlite.h"
#include "pkg/error/error_code.h"
#include "pkg/util/file/file.h"
#include "pkg/util/log/log.h"
// #include <ifstream>

namespace xbrother {
namespace xboard {

StorageOptionDBHelper *StorageOptionDBHelper::g_pStorageOptionDBHelper = new StorageOptionDBHelper;

int StorageOptionDBHelper::Init(const std::string &path) {
  if (!xbrother::util::FileExist(path)) {
    Error("bnorth:{} db config not exst!", path);
    return NOT_EXIST_ERROR;
  }

  nlohmann::json jsFtpCfg;
  std::ifstream file(path);
  if (!file.is_open()) {
    Error("bnorth: open ftpconfig not exit!");
    return RULE_PARSE_ERROR;
  }
  file >> jsFtpCfg;
  if (jsFtpCfg.is_discarded()) {
    Error("bnorth: parse json error");
    return RULE_PARSE_ERROR;
  }
  if (!jsFtpCfg.contains("db")) {
    Error("bnorth: parse json error");
    return RULE_PARSE_ERROR;
  }
  auto dbJs = jsFtpCfg["db"];
  std::string dbPath = dbJs["path"];

  m_optionDB = std::make_shared<StorageOptionDBSqlite>();
  return m_optionDB->Init(dbPath);
}

}  // namespace xboard
}  // namespace xbrother
