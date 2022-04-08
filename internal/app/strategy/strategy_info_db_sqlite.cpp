#include "internal/app/strategy/strategy_info_db_sqlite.h"

#include "configs/config_json.h"
#include "internal/pkg/config/sqliteconf.h"
#include "internal/pkg/env/env.h"
#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"
#include "third_party/grpc/third_party/protobuf/src/google/protobuf/util/json_util.h"

#define STRATEGY_NAME_LENGTH_MAX 128
#define STRATEGY_CONTENT_LENGTH_MAX 3500

using google::protobuf::stringpiece_internal::StringPiece;
using google::protobuf::util::JsonStringToMessage;
using google::protobuf::util::MessageToJsonString;

namespace xbrother {
namespace xboard {

StrategyInfoDBSqlite::StrategyInfoDBSqlite() : db_(NULL) {}

StrategyInfoDBSqlite::~StrategyInfoDBSqlite() {
  //关闭数据库
  if (db_) sqlite3_close(db_);
}

int StrategyInfoDBSqlite::Init(const std::string &conf) {
  int ret = 0;

  //根据环境配置组合生成Sqlite配置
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
      "CREATE TABLE IF NOT EXISTS strategy ("
      "name					TEXT		NOT NULL, "
      "create_timestamp		INTEGER		DEFAULT 0, "
      "run_timestamp		INTEGER		DEFAULT 0, "
      "run_status			TINYINT		DEFAULT 0, "
      "error_msg			TEXT		DEFAULT '', "
      "enable				TINYINT		DEFAULT 0, "
      "content				TEXT		DEFAULT '', "
      "PRIMARY KEY (name)"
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

int StrategyInfoDBSqlite::GetAllStrategy(std::vector<StrategyRecord> &records) {
  //构造全量查询语句
  char sql[128] = {0};
  snprintf(sql, sizeof(sql),
           "SELECT name,create_timestamp,run_timestamp,run_status,error_msg,enable,content "
           "FROM strategy");

  //全量查询
  char *errMsg = 0;
  int ret = sqlite3_exec(
      db_, sql,
      [](void *data, int argc, char **argv, char **columnName) -> int {
        if (argc == 7) {
          StrategyRecord record;
          StrategyDesc *desc = record.mutable_desc();
          desc->set_name(argv[0]);
          desc->set_create_timestamp(strtoull(argv[1], NULL, 10));
          desc->set_run_timestamp(strtoull(argv[2], NULL, 10));
          desc->set_run_status(atoi(argv[3]));
          desc->set_error_msg(argv[4]);
          desc->set_enable(argv[5][0] == '1' ? true : false);
          StrategyContent *content = record.mutable_content();
          JsonStringToMessage(StringPiece(argv[6], strlen(argv[6])), content);
          std::vector<StrategyRecord> *res = (std::vector<StrategyRecord> *)data;
          res->emplace_back(record);
          return 0;
        } else {
          Error("sql output column size:{} is wrong", argc);
          return -1;
        }
      },
      (void *)(&records), &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  return SUCCESS_X;
}

int StrategyInfoDBSqlite::GetStrategyList(const GetStrategyListReq *request, GetStrategyListResp *response) {
  //构造分页查询语句
  int number = request->number();
  int size = request->size();
  char sql[256] = {0};
  snprintf(sql, sizeof(sql),
           "SELECT name,create_timestamp,run_timestamp,run_status,error_msg,enable "
           "FROM strategy ORDER BY create_timestamp DESC LIMIT %d OFFSET %d",
           size, size * (number - 1));

  //分页查询
  char *errMsg = 0;
  int ret = sqlite3_exec(
      db_, sql,
      [](void *data, int argc, char **argv, char **columnName) -> int {
        if (argc == 6) {
          GetStrategyListResp *res = (GetStrategyListResp *)data;
          StrategyDesc *desc = res->add_strategy();
          desc->set_name(argv[0]);
          desc->set_create_timestamp(strtoull(argv[1], NULL, 10));
          desc->set_run_timestamp(strtoull(argv[2], NULL, 10));
          desc->set_run_status(atoi(argv[3]));
          desc->set_error_msg(argv[4]);
          desc->set_enable(argv[5][0] == '1' ? true : false);
          return 0;
        } else {
          Error("sql output column size:{} is wrong", argc);
          return -1;
        }
      },
      (void *)response, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  snprintf(sql, sizeof(sql), "SELECT count(name) from strategy");
  //分页查询
  char *errMsg1 = 0;
  ret = sqlite3_exec(
      db_, sql,
      [](void *data, int argc, char **argv, char **columnName) -> int {
        if (argc > 0) {
          GetStrategyListResp *res = (GetStrategyListResp *)data;
          int count_get = std::atoi(argv[0]);
          res->set_total(count_get);
          return 0;
        } else {
          Error("select count error");
          return -1;
        }
      },
      (void *)response, &errMsg1);

  return SUCCESS_X;
}

int StrategyInfoDBSqlite::GetStrategyRecord(const StrategyName *request, StrategyRecord *response) {
  if (request->name().size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;

  //构造单个记录查询语句
  char sql[256] = {0};
  snprintf(sql, sizeof(sql),
           "SELECT name,create_timestamp,run_timestamp,run_status,error_msg,enable,content "
           "FROM strategy WHERE name = '%s'",
           request->name().c_str());

  //单个记录查询
  char *errMsg = 0;
  int ret = sqlite3_exec(
      db_, sql,
      [](void *data, int argc, char **argv, char **columnName) -> int {
        if (argc == 7) {
          StrategyRecord *res = (StrategyRecord *)data;
          StrategyDesc *desc = res->mutable_desc();
          desc->set_name(argv[0]);
          desc->set_create_timestamp(strtoull(argv[1], NULL, 10));
          desc->set_run_timestamp(strtoull(argv[2], NULL, 10));
          desc->set_run_status(atoi(argv[3]));
          desc->set_error_msg(argv[4]);
          desc->set_enable(argv[5][0] == '1' ? true : false);
          StrategyContent *content = res->mutable_content();
          JsonStringToMessage(StringPiece(argv[6], strlen(argv[6])), content);
          return 0;
        } else {
          Error("sql output column size:{} is wrong", argc);
          return -1;
        }
      },
      (void *)response, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  return SUCCESS_X;
}

int StrategyInfoDBSqlite::GetStrategyContent(const StrategyName *request, StrategyContent *response) {
  if (request->name().size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;

  //构造单个策略查询语句
  char sql[256] = {0};
  snprintf(sql, sizeof(sql),
           "SELECT content "
           "FROM strategy WHERE name = '%s'",
           request->name().c_str());

  //单个策略查询
  char *errMsg = 0;
  int ret = sqlite3_exec(
      db_, sql,
      [](void *data, int argc, char **argv, char **columnName) -> int {
        if (argc == 1) {
          StrategyContent *res = (StrategyContent *)data;
          JsonStringToMessage(StringPiece(argv[0], strlen(argv[0])), res);
          return 0;
        } else {
          Error("sql output column size:{} is wrong", argc);
          return -1;
        }
      },
      (void *)response, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  return SUCCESS_X;
}

int StrategyInfoDBSqlite::GetStrategyDesc(const StrategyName *request, StrategyDesc *response) {
  if (request->name().size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;

  //构造获取策略描述信息的语句
  char sql[256] = {0};
  snprintf(sql, sizeof(sql),
           "SELECT name,create_timestamp,run_timestamp,run_status,error_msg,enable "
           "FROM strategy WHERE name = '%s'",
           request->name().c_str());

  //获取策略描述信息
  char *errMsg = 0;
  int ret = sqlite3_exec(
      db_, sql,
      [](void *data, int argc, char **argv, char **columnName) -> int {
        if (argc == 6) {
          StrategyDesc *desc = (StrategyDesc *)data;
          desc->set_name(argv[0]);
          desc->set_create_timestamp(strtoull(argv[1], NULL, 10));
          desc->set_run_timestamp(strtoull(argv[2], NULL, 10));
          desc->set_run_status(atoi(argv[3]));
          desc->set_error_msg(argv[4]);
          desc->set_enable(argv[5][0] == '1' ? true : false);
          return 0;
        } else {
          Error("sql output column size:{} is wrong", argc);
          return -1;
        }
      },
      (void *)response, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  return SUCCESS_X;
}

int StrategyInfoDBSqlite::UpdateStrategyRecord(const StrategyRecord *record) {
  //策略内容序列化
  std::string data;
  MessageToJsonString(record->content(), &data);

  if (record->desc().name().size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;
  if (data.size() > STRATEGY_CONTENT_LENGTH_MAX) return STRATEGY_CONTENT_TOO_LONG;

  //构造策略记录更新语句
  char sql[4096] = {0};
  snprintf(sql, sizeof(sql),
#ifdef BIT32
           "REPLACE INTO strategy "
           "(name,create_timestamp,run_timestamp,run_status,error_msg,enable,content) "
           "VALUES ('%s',%llu,%llu,%d,'%s',%d,'%s')",
           record->desc().name().c_str(), static_cast<long long unsigned int>(record->desc().create_timestamp()),
           static_cast<long long unsigned int>(record->desc().run_timestamp()), record->desc().run_status(), record->desc().error_msg().c_str(),
           record->desc().enable() ? 1 : 0, data.c_str());
#else
           "REPLACE INTO strategy "
           "(name,create_timestamp,run_timestamp,run_status,error_msg,enable,content) "
           "VALUES ('%s',%lu,%lu,%d,'%s',%d,'%s')",
           record->desc().name().c_str(), static_cast<long unsigned int>(record->desc().create_timestamp()),
           static_cast<long unsigned int>(record->desc().run_timestamp()), record->desc().run_status(), record->desc().error_msg().c_str(),
           record->desc().enable() ? 1 : 0, data.c_str());
#endif

  //策略记录更新
  char *errMsg = 0;
  int ret = sqlite3_exec(db_, sql, NULL, 0, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  Info("update strategy:{} record success, create_timestamp:{} run_timestamp:{} run_status:{} error_msg:{} enable:{} content:{}", record->desc().name().c_str(),
       record->desc().create_timestamp(), record->desc().run_timestamp(), record->desc().run_status(), record->desc().error_msg().c_str(),
       record->desc().enable() ? 1 : 0, data.c_str());

  return SUCCESS_X;
}

int StrategyInfoDBSqlite::UpdateStrategyContent(const StrategyContent *content) {
  //检查是否已有策略
  StrategyName request;
  StrategyDesc response;
  request.set_name(content->name());
  int ret = GetStrategyDesc(&request, &response);
  if (ret != SUCCESS_X) return ret;

  //策略内容序列化
  std::string data;
  MessageToJsonString(*content, &data);

  if (content->name().size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;
  if (data.size() > STRATEGY_CONTENT_LENGTH_MAX) return STRATEGY_CONTENT_TOO_LONG;

  //构造策略内容更新语句
  char sql[4096] = {0};
  if (response.name().empty()) {  //新增策略
    snprintf(sql, sizeof(sql),
             "INSERT INTO strategy "
             "(name,create_timestamp,enable,content) "
             "VALUES ('%s',%lu,'%d','%s')",
             content->name().c_str(), time(nullptr), true, data.c_str());
  } else {  //更新策略
    snprintf(sql, sizeof(sql),
             "UPDATE strategy "
             "SET content = '%s' "
             "WHERE name = '%s'",
             data.c_str(), content->name().c_str());
  }

  //策略内容更新
  char *errMsg = 0;
  ret = sqlite3_exec(db_, sql, NULL, 0, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  Info("update strategy:{} content:{} success", content->name().c_str(), data.c_str());

  return SUCCESS_X;
}

int StrategyInfoDBSqlite::UpdateStrategyDesc(const StrategyDesc *desc) {
  if (desc->name().size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;

  //构造策略描述更新语句
  char sql[512] = {0};
  snprintf(sql, sizeof(sql),
#ifdef BIT32
           "UPDATE strategy "
           "SET (create_timestamp,run_timestamp,run_status,error_msg,enable) = (%llu,%llu,%d,'%s',%d) "
           "WHERE name = '%s'",
           static_cast<long long unsigned int>(desc->create_timestamp()), static_cast<long long unsigned int>(desc->run_timestamp()), desc->run_status(),
           desc->error_msg().c_str(), desc->enable() ? 1 : 0, desc->name().c_str());
#else
           "UPDATE strategy "
           "SET (create_timestamp,run_timestamp,run_status,error_msg,enable) = (%lu,%lu,%d,'%s',%d) "
           "WHERE name = '%s'",
           static_cast<long unsigned int>(desc->create_timestamp()), static_cast<long unsigned int>(desc->run_timestamp()), desc->run_status(),
           desc->error_msg().c_str(), desc->enable() ? 1 : 0, desc->name().c_str());
#endif

  //策略记录更新
  char *errMsg = 0;
  int ret = sqlite3_exec(db_, sql, NULL, 0, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  Info("update strategy:{} desc success, create_timestamp:{} run_timestamp:{} run_status:{} error_msg:{} enable:{}", desc->name().c_str(),
       desc->create_timestamp(), desc->run_timestamp(), desc->run_status(), desc->error_msg().c_str(), desc->enable() ? 1 : 0);

  return SUCCESS_X;
}

int StrategyInfoDBSqlite::UpdateStrategyStatus(const PostStrategyStatusReq *request) {
  if (request->name().size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;

  //构造更新策略开启标志的语句
  char sql[256] = {0};
  snprintf(sql, sizeof(sql),
           "UPDATE strategy "
           "SET enable = %d "
           "WHERE name = '%s'",
           request->enable() ? 1 : 0, request->name().c_str());

  //更新策略开启标志
  char *errMsg = 0;
  int ret = sqlite3_exec(db_, sql, NULL, 0, &errMsg);
  if (ret != SQLITE_OK) {
    Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
    sqlite3_free(errMsg);
    return SQLITE_EXEC_ERROR;
  }

  Info("update strategy:{} status:{} success", request->name().c_str(), request->enable() ? 1 : 0);

  return SUCCESS_X;
}

int StrategyInfoDBSqlite::DelStrategy(const StrategyNames *request) {
  int ret = 0;
  char sql[256] = {0};
  int size = request->names_size();

  //删除每个策略
  for (int i = 0; i < size; ++i) {
    if (request->names(i).size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;

    snprintf(sql, sizeof(sql),
             "DELETE FROM strategy "
             "WHERE name = '%s'",
             request->names(i).c_str());

    char *errMsg = 0;
    ret = sqlite3_exec(db_, sql, NULL, 0, &errMsg);
    if (ret != SQLITE_OK) {
      Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
      sqlite3_free(errMsg);
      return SQLITE_EXEC_ERROR;
    }

    Info("delete strategy:{} success", request->names(i).c_str());
  }

  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
