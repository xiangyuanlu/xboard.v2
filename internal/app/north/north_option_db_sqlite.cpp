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

NorthOptionDBSqlite::NorthOptionDBSqlite() : db_(NULL) {}

NorthOptionDBSqlite::~NorthOptionDBSqlite() {
  //关闭数据库
  if (db_) sqlite3_close(db_);
}

int NorthOptionDBSqlite::Init(const std::string &conf) {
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

int NorthOptionDBSqlite::GetAllOption(std::unordered_map<std::string, XnorthOption> &options) {
  //构造全量查询语句
  char sql[256] = {0};
  snprintf(sql, sizeof(sql),
           "SELECT id,option "
           "FROM north");

  //全量查询
  char *errMsg = 0;
  int ret = sqlite3_exec(
      db_, sql,
      [](void *data, int argc, char **argv, char **columnName) -> int {
        if (argc == 2) {
          std::unordered_map<std::string, XnorthOption> *res = (std::unordered_map<std::string, XnorthOption> *)data;

          //北向代理选项反序列化
          XnorthOption option;
          Status status = JsonStringToMessage(StringPiece(argv[1], strlen(argv[1])), &option);
          if (status.ok()) {
            res->emplace(argv[0], option);
          } else {
            Error("JsonStringToMessage failed:{}", status.ToString());
            return PROTOBUF_PARSE_ERROR;
          }

          return 0;
        } else {
          Error("sql output column size:{} is wrong", argc);
          return -1;
        }
      },
      (void *)(&options), &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  return SUCCESS_X;
}

int NorthOptionDBSqlite::UpdateOption(const std::string &id, const XnorthOption &option) {
  //北向代理选项序列化
  int ret = 0;
  std::string optionData;
  Status status = MessageToJsonString(option, &optionData);
  if (!status.ok()) {
    Error("MessageToJsonString failed:{}", status.ToString());
    return PROTOBUF_SERIAL_ERROR;
  }

  //构造代理选项更新语句
  char sql[1024] = {0};
  snprintf(sql, sizeof(sql),
           "REPLACE INTO north "
           "(id,option) "
           "VALUES ('%s','%s')",
           id.c_str(), optionData.c_str());

  //存储代理选项，选项id为key，选项序列化结果为value
  char *errMsg = 0;
  ret = sqlite3_exec(db_, sql, NULL, 0, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  Info("Update option:{} success", optionData);
  return SUCCESS_X;
}

int NorthOptionDBSqlite::DeleteOption(const std::string &id) {
  //构造代理选项删除语句
  char sql[1024] = {0};
  snprintf(sql, sizeof(sql),
           "DELETE FROM north "
           "WHERE id='%s'",
           id.c_str());

  //删除代理选项
  char *errMsg = 0;
  int ret = sqlite3_exec(db_, sql, NULL, 0, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  Info("Delete optionID:{} success", id);
  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
