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

StrategyInfoDBSqlite::StrategyInfoDBSqlite() : db_(NULL), stmt_get_(NULL), stmt_get_list_(NULL), stmt_count_(NULL), stmt_update_(NULL), stmt_del_(NULL) {}

StrategyInfoDBSqlite::~StrategyInfoDBSqlite() {
  //关闭数据库
  if (stmt_get_) sqlite3_finalize(stmt_get_);
  if (stmt_get_list_) sqlite3_finalize(stmt_get_list_);
  if (stmt_update_) sqlite3_finalize(stmt_update_);
  if (stmt_del_) sqlite3_finalize(stmt_del_);
  if (stmt_count_) sqlite3_finalize(stmt_count_);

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
  int rc = 0;
  if (stmt_get_ == NULL) {
    std::string sql = "SELECT name,create_timestamp,run_timestamp,run_status,error_msg,enable,content FROM strategy";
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
  sqlite3_reset(stmt_get_);

  while (sqlite3_step(stmt_get_) == SQLITE_ROW) {
    StrategyRecord record;
    StrategyDesc *desc = record.mutable_desc();
    char *name = (char *)sqlite3_column_text(stmt_get_, 0);
    char *c_time = (char *)sqlite3_column_text(stmt_get_, 1);
    char *r_time = (char *)sqlite3_column_text(stmt_get_, 2);
    char *status = (char *)sqlite3_column_text(stmt_get_, 3);
    char *err_msg = (char *)sqlite3_column_text(stmt_get_, 4);
    char *enable = (char *)sqlite3_column_text(stmt_get_, 5);
    char *cont_get = (char *)sqlite3_column_text(stmt_get_, 6);

    if (name) desc->set_name(name);
    if (c_time) desc->set_create_timestamp(strtoull(c_time, NULL, 10));
    if (r_time) desc->set_run_timestamp(strtoull(r_time, NULL, 10));
    if (status) desc->set_run_status(atoi(status));
    if (err_msg) desc->set_error_msg(err_msg);
    if (enable) desc->set_enable(enable[0] == '1' ? true : false);
    StrategyContent *content = record.mutable_content();
    //外部传入改不动
    if (cont_get) JsonStringToMessage(StringPiece(cont_get, strlen(cont_get)), content);//NOSONAR
    records.emplace_back(record);
  }
  //  sqlite3_reset(stmt_get_);
  sqlite3_finalize(stmt_get_);
  stmt_get_ = NULL;
  return SUCCESS_X;
}

int StrategyInfoDBSqlite::GetStrategyList(const GetStrategyListReq *request, GetStrategyListResp *response) {
  //构造分页查询语句
  int number = request->number();
  int size = request->size();
  int off_set = size * (number - 1);
  char off_char[12];
  memset(off_char, 0, 12);
  char size_char[12];
  memset(size_char, 0, 12);

  snprintf(off_char, sizeof(off_char), "%d", off_set);
  snprintf(size_char, sizeof(size_char), "%d", size);

  int rc = 0;
  if (stmt_get_list_ == NULL) {
    std::string sql =
        "SELECT name,create_timestamp,run_timestamp,run_status,error_msg,enable FROM strategy ORDER BY create_timestamp DESC LIMIT (?) OFFSET (?)";
    rc = sqlite3_prepare_v2(db_, sql.c_str(), sql.size(), &stmt_get_list_, NULL);
    if (rc != SQLITE_OK) {
      if (stmt_get_list_ != NULL) {
        sqlite3_finalize(stmt_get_list_);
        stmt_get_list_ = NULL;
      }
      Error("sqlite3_prepare_v2 sql:{} failed.", sql.c_str());
      return SQLITE_EXEC_ERROR;
    }
  }
  sqlite3_reset(stmt_get_list_);

  //安全 误报
  if (sqlite3_bind_text(stmt_get_list_, 1, size_char, strlen(size_char), NULL) != SQLITE_OK) {//NOSONAR
    Error("sqlite3_bind_text size:{} failed", size_char);
    if (stmt_get_list_ != NULL) {
      sqlite3_finalize(stmt_get_list_);
    }
    stmt_get_list_ = NULL;
    return SQLITE_EXEC_ERROR;
  }
  //安全 误报
  if (sqlite3_bind_text(stmt_get_list_, 2, off_char, strlen(off_char), NULL) != SQLITE_OK) {//NOSONAR
    Error("sqlite3_bind_text offset:{} failed", strlen(off_char));//NOSONAR
    if (stmt_get_list_ != NULL) {
      sqlite3_finalize(stmt_get_list_);
    }
    stmt_get_list_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  while (sqlite3_step(stmt_get_list_) == SQLITE_ROW) {
    StrategyDesc *desc = response->add_strategy();
    char *name = (char *)sqlite3_column_text(stmt_get_list_, 0);
    char *c_time = (char *)sqlite3_column_text(stmt_get_list_, 1);
    char *r_time = (char *)sqlite3_column_text(stmt_get_list_, 2);
    char *status = (char *)sqlite3_column_text(stmt_get_list_, 3);
    char *err_msg = (char *)sqlite3_column_text(stmt_get_list_, 4);
    char *enable = (char *)sqlite3_column_text(stmt_get_list_, 5);

    if (name) desc->set_name(name);
    if (c_time) desc->set_create_timestamp(strtoull(c_time, NULL, 10));
    if (r_time) desc->set_run_timestamp(strtoull(r_time, NULL, 10));
    if (status) desc->set_run_status(atoi(status));
    if (err_msg) desc->set_error_msg(err_msg);
    if (enable) desc->set_enable(enable[0] == '1' ? true : false);
  }

  if (stmt_count_ == NULL) {
    std::string sql = "SELECT count(name) from strategy";
    rc = sqlite3_prepare_v2(db_, sql.c_str(), sql.size(), &stmt_count_, NULL);
    if (rc != SQLITE_OK) {
      if (stmt_count_ != NULL) {
        sqlite3_finalize(stmt_count_);
        stmt_count_ = NULL;
      }
      Error("sqlite3_prepare_v2 sql:{} failed.", sql.c_str());
      return SQLITE_EXEC_ERROR;
    }
  }
  sqlite3_reset(stmt_count_);

  while (sqlite3_step(stmt_count_) == SQLITE_ROW) {
    char *count_char = (char *)sqlite3_column_text(stmt_count_, 0);
    int count_get = std::atoi(count_char);
    response->set_total(count_get);
  }
  return SUCCESS_X;
}

int StrategyInfoDBSqlite::GetStrategyRecord(const StrategyName *request, StrategyRecord *response) {
  if (request->name().size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;
  char *name_req = (char *)request->name().c_str();

  int rc = 0;
  if (stmt_get_ == NULL) {
    std::string sql = "SELECT name,create_timestamp,run_timestamp,run_status,error_msg,enable,content FROM strategy WHERE name = ?";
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

  sqlite3_reset(stmt_get_);
  if (sqlite3_bind_text(stmt_get_, 1, name_req, request->name().length(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text name:{} failed", name_req);
    if (stmt_get_ != NULL) {
      sqlite3_finalize(stmt_get_);
    }
    stmt_get_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  while (sqlite3_step(stmt_get_) == SQLITE_ROW) {
    StrategyDesc *desc = response->mutable_desc();

    char *name = (char *)sqlite3_column_text(stmt_get_, 0);
    char *c_time = (char *)sqlite3_column_text(stmt_get_, 1);
    char *r_time = (char *)sqlite3_column_text(stmt_get_, 2);
    char *status = (char *)sqlite3_column_text(stmt_get_, 3);
    char *err_msg = (char *)sqlite3_column_text(stmt_get_, 4);
    char *enable = (char *)sqlite3_column_text(stmt_get_, 5);
    char *cont_get = (char *)sqlite3_column_text(stmt_get_, 6);

    if (name) desc->set_name(name);
    if (c_time) desc->set_create_timestamp(strtoull(c_time, NULL, 10));
    if (r_time) desc->set_run_timestamp(strtoull(r_time, NULL, 10));
    if (status) desc->set_run_status(atoi(status));
    if (err_msg) desc->set_error_msg(err_msg);
    if (enable) desc->set_enable(enable[0] == '1' ? true : false);
    StrategyContent *content = response->mutable_content();
    //外部传入，改不动
    if (cont_get) JsonStringToMessage(StringPiece(cont_get, strlen(cont_get)), content);//NOSONAR
  }
  //  sqlite3_reset(stmt_get_);
  sqlite3_finalize(stmt_get_);
  stmt_get_ = NULL;
  return SUCCESS_X;
}

int StrategyInfoDBSqlite::GetStrategyContent(const StrategyName *request, StrategyContent *response) {
  if (request->name().size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;

  char *name_req = (char *)request->name().c_str();
  int rc = 0;
  if (stmt_get_ == NULL) {
    std::string sql = "SELECT content FROM strategy WHERE name = ?";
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

  sqlite3_reset(stmt_get_);
  //外部传入，改不动
  if (sqlite3_bind_text(stmt_get_, 1, name_req, strlen(name_req), NULL) != SQLITE_OK) {//NOSONAR
    Error("sqlite3_bind_text name:{} failed", name_req);
    if (stmt_get_ != NULL) {
      sqlite3_finalize(stmt_get_);
    }
    stmt_get_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  while (sqlite3_step(stmt_get_) == SQLITE_ROW) {
    char *content_str = (char *)sqlite3_column_text(stmt_get_, 0);
    if (content_str) {
      //外部传入，改不动
      JsonStringToMessage(StringPiece(content_str, strlen(content_str)), response);//NOSONAR
    } else {
      Error("sql GetStrategyContent is wrong");
    }
  }
  //  sqlite3_reset(stmt_get_);
  sqlite3_finalize(stmt_get_);
  stmt_get_ = NULL;
  return SUCCESS_X;
}

int StrategyInfoDBSqlite::GetStrategyDesc(const StrategyName *request, StrategyDesc *response) {
  if (request->name().size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;

  char *name_req = (char *)request->name().c_str();
  int rc = 0;
  if (stmt_get_ == NULL) {
    std::string sql = "SELECT name,create_timestamp,run_timestamp,run_status,error_msg,enable FROM strategy WHERE name = ?";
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

  sqlite3_reset(stmt_get_);
  if (sqlite3_bind_text(stmt_get_, 1, name_req, request->name().length(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text name:{} failed", name_req);
    if (stmt_get_ != NULL) {
      sqlite3_finalize(stmt_get_);
    }
    stmt_get_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  while (sqlite3_step(stmt_get_) == SQLITE_ROW) {
    char *name = (char *)sqlite3_column_text(stmt_get_, 0);
    char *c_time = (char *)sqlite3_column_text(stmt_get_, 1);
    char *r_time = (char *)sqlite3_column_text(stmt_get_, 2);
    char *status = (char *)sqlite3_column_text(stmt_get_, 3);
    char *err_msg = (char *)sqlite3_column_text(stmt_get_, 4);
    char *enable = (char *)sqlite3_column_text(stmt_get_, 5);

    if (name) response->set_name(name);
    if (c_time) response->set_create_timestamp(strtoull(c_time, NULL, 10));
    if (r_time) response->set_run_timestamp(strtoull(r_time, NULL, 10));
    if (status) response->set_run_status(atoi(status));
    if (err_msg) response->set_error_msg(err_msg);
    if (enable) response->set_enable(enable[0] == '1' ? true : false);
  }
  //  sqlite3_reset(stmt_get_);
  sqlite3_finalize(stmt_get_);
  stmt_get_ = NULL;
  return SUCCESS_X;
}

int StrategyInfoDBSqlite::UpdateStrategyRecord(const StrategyRecord *record) {
  //策略内容序列化
  std::string data;
  MessageToJsonString(record->content(), &data);

  if (record->desc().name().size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;
  if (data.size() > STRATEGY_CONTENT_LENGTH_MAX) return STRATEGY_CONTENT_TOO_LONG;

  int rc = 0;
  if (stmt_update_ == NULL) {
    std::string sql = "REPLACE INTO strategy (name,create_timestamp,run_timestamp,run_status,error_msg,enable,content) VALUES (?,?,?,?,?,?,?)";
    rc = sqlite3_prepare_v2(db_, sql.c_str(), sql.size(), &stmt_update_, NULL);
    if (rc != SQLITE_OK) {
      if (stmt_update_ != NULL) {
        sqlite3_finalize(stmt_update_);
        stmt_update_ = NULL;
      }
      Error("sqlite3_prepare_v2 sql:{} failed.", sql.c_str());
      return SQLITE_EXEC_ERROR;
    }
  }

  sqlite3_reset(stmt_update_);
  char *name_req = (char *)record->desc().name().c_str();
  if (sqlite3_bind_text(stmt_update_, 1, name_req, record->desc().name().length(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text name:{} failed", name_req);
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_int64(stmt_update_, 2, record->desc().create_timestamp()) != SQLITE_OK) {
    Error("sqlite3_bind_int64 create time failed");
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_int64(stmt_update_, 3, record->desc().run_timestamp()) != SQLITE_OK) {
    Error("sqlite3_bind_text run time:{} failed");
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_int(stmt_update_, 4, record->desc().run_status()) != SQLITE_OK) {
    Error("sqlite3_bind_int run status failed");
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  char *err_req = (char *)record->desc().error_msg().c_str();
  if (sqlite3_bind_text(stmt_update_, 5, err_req, record->desc().error_msg().length(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text run errmsg:{} failed", err_req);
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_int(stmt_update_, 6, record->desc().enable()) != SQLITE_OK) {
    Error("sqlite3_bind_int run enable failed");
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  char *data_req = (char *)record->desc().name().c_str();
  if (sqlite3_bind_text(stmt_update_, 7, data_req, record->desc().name().length(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text run data:{} failed", data.c_str());
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  rc = sqlite3_step(stmt_update_);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step failed, name:{} data:{} rc:{}", record->desc().name().c_str(), data.c_str(), rc);
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  Debug("update strategy:{} record success, create_timestamp:{} run_timestamp:{} run_status:{} error_msg:{} enable:{} content:{}",
        record->desc().name().c_str(), record->desc().create_timestamp(), record->desc().run_timestamp(), record->desc().run_status(),
        record->desc().error_msg().c_str(), record->desc().enable() ? 1 : 0, data.c_str());

  sqlite3_finalize(stmt_update_);
  stmt_update_ = NULL;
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

  std::string sql = "";
  int rc = 0;

  if (response.name().empty()) {
    if (stmt_update_ == NULL) {
      sql = "INSERT INTO strategy (name,create_timestamp,enable,content) VALUES (?,?,?,?);";
      rc = sqlite3_prepare_v2(db_, sql.c_str(), sql.size(), &stmt_update_, NULL);
      if (rc != SQLITE_OK) {
        if (stmt_update_ != NULL) {
          sqlite3_finalize(stmt_update_);
          stmt_update_ = NULL;
        }
        Error("sqlite3_prepare_v2 sql:{} failed.", sql.c_str());
        return SQLITE_EXEC_ERROR;
      }
    }

    sqlite3_reset(stmt_update_);
    char *name_req = (char *)content->name().c_str();
    if (sqlite3_bind_text(stmt_update_, 1, name_req, content->name().length(), NULL) != SQLITE_OK) {
      Error("sqlite3_bind_text name failed");
      if (stmt_update_ != NULL) {
        sqlite3_finalize(stmt_update_);
      }
      stmt_update_ = NULL;
      return SQLITE_EXEC_ERROR;
    }

    if (sqlite3_bind_int64(stmt_update_, 2, time(nullptr)) != SQLITE_OK) {
      Error("sqlite3_bind_int64 failed");
      if (stmt_update_ != NULL) {
        sqlite3_finalize(stmt_update_);
      }
      stmt_update_ = NULL;
      return SQLITE_EXEC_ERROR;
    }

    if (sqlite3_bind_int(stmt_update_, 3, 1) != SQLITE_OK) {
      Error("sqlite3_bind_int failed");
      if (stmt_update_ != NULL) {
        sqlite3_finalize(stmt_update_);
      }
      stmt_update_ = NULL;
      return SQLITE_EXEC_ERROR;
    }
    char *data_req = (char *)data.c_str();
    if (sqlite3_bind_text(stmt_update_, 4, data_req, data.length(), NULL) != SQLITE_OK) {
      Error("sqlite3_bind_text name:{} failed", data.c_str());
      if (stmt_update_ != NULL) {
        sqlite3_finalize(stmt_update_);
      }
      stmt_update_ = NULL;
      return SQLITE_EXEC_ERROR;
    }
  } else {
    if (stmt_update_ == NULL) {
      sql = "UPDATE strategy SET content = ? WHERE name = ?";
      rc = sqlite3_prepare_v2(db_, sql.c_str(), sql.size(), &stmt_update_, NULL);
      if (rc != SQLITE_OK) {
        if (stmt_update_ != NULL) {
          sqlite3_finalize(stmt_update_);
          stmt_update_ = NULL;
        }
        Error("sqlite3_prepare_v2 sql:{} failed.", sql.c_str());
        return SQLITE_EXEC_ERROR;
      }
    }

    sqlite3_reset(stmt_update_);
    char *data_req = (char *)data.c_str();
    if (sqlite3_bind_text(stmt_update_, 1, data_req, data.length(), NULL) != SQLITE_OK) {
      Error("sqlite3_bind_text date:{} failed", data);
      if (stmt_update_ != NULL) {
        sqlite3_finalize(stmt_update_);
      }
      stmt_update_ = NULL;
      return SQLITE_EXEC_ERROR;
    }
    char *name_req = (char *)content->name().c_str();
    if (sqlite3_bind_text(stmt_update_, 2, name_req, content->name().length(), NULL) != SQLITE_OK) {
      Error("sqlite3_bind_text :{} failed", name_req);
      if (stmt_update_ != NULL) {
        sqlite3_finalize(stmt_update_);
      }
      stmt_update_ = NULL;
      return SQLITE_EXEC_ERROR;
    }
  }

  rc = sqlite3_step(stmt_update_);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step failed, name:{} data:{} rc:{}", content->name().c_str(), data.c_str(), rc);
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }
  Info("update strategy:{} content:{} success", content->name().c_str(), data.c_str());

  sqlite3_finalize(stmt_update_);
  stmt_update_ = NULL;

  return SUCCESS_X;
}

int StrategyInfoDBSqlite::UpdateStrategyDesc(const StrategyDesc *desc) {
  if (desc->name().size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;

  int rc = 0;
  if (stmt_update_ == NULL) {
    std::string sql = "UPDATE strategy SET (create_timestamp,run_timestamp,run_status,error_msg,enable) = (?,?,?,?,?) WHERE name = ?";
    rc = sqlite3_prepare_v2(db_, sql.c_str(), sql.size(), &stmt_update_, NULL);
    if (rc != SQLITE_OK) {
      if (stmt_update_ != NULL) {
        sqlite3_finalize(stmt_update_);
        stmt_update_ = NULL;
      }
      Error("sqlite3_prepare_v2 sql:{} failed.", sql.c_str());
      return SQLITE_EXEC_ERROR;
    }
  }

  sqlite3_reset(stmt_update_);
  if (sqlite3_bind_int64(stmt_update_, 1, desc->create_timestamp()) != SQLITE_OK) {
    Error("sqlite3_bind_int64 create time failed");
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_int64(stmt_update_, 2, desc->run_timestamp()) != SQLITE_OK) {
    Error("sqlite3_bind_text run time:{} failed");
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_int(stmt_update_, 3, desc->run_status()) != SQLITE_OK) {
    Error("sqlite3_bind_int run status failed");
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  char *err_req = (char *)desc->error_msg().c_str();
  if (sqlite3_bind_text(stmt_update_, 4, err_req, desc->error_msg().length(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text run errmsg:{} failed", err_req);
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  if (sqlite3_bind_int(stmt_update_, 5, desc->enable()) != SQLITE_OK) {
    Error("sqlite3_bind_int run enable failed");
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  char *name_req = (char *)desc->name().c_str();
  if (sqlite3_bind_text(stmt_update_, 6, name_req, desc->name().length(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text name:{} failed", name_req);
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  rc = sqlite3_step(stmt_update_);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step failed, name:{} rc:{}", desc->name().c_str(), rc);
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  Debug("update strategy:{} desc success, create_timestamp:{} run_timestamp:{} run_status:{} error_msg:{} enable:{}", desc->name().c_str(),
        desc->create_timestamp(), desc->run_timestamp(), desc->run_status(), desc->error_msg().c_str(), desc->enable() ? 1 : 0);

  sqlite3_finalize(stmt_update_);
  stmt_update_ = NULL;
  return SUCCESS_X;
}

int StrategyInfoDBSqlite::UpdateStrategyStatus(const PostStrategyStatusReq *request) {
  if (request->name().size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;

  int rc = 0;
  if (stmt_update_ == NULL) {
    std::string sql = "UPDATE strategy SET enable = ? WHERE name = ?";
    rc = sqlite3_prepare_v2(db_, sql.c_str(), sql.size(), &stmt_update_, NULL);
    if (rc != SQLITE_OK) {
      if (stmt_update_ != NULL) {
        sqlite3_finalize(stmt_update_);
        stmt_update_ = NULL;
      }
      Error("sqlite3_prepare_v2 sql:{} failed.", sql.c_str());
      return SQLITE_EXEC_ERROR;
    }
  }

  sqlite3_reset(stmt_update_);
  if (sqlite3_bind_int(stmt_update_, 1, request->enable()) != SQLITE_OK) {
    Error("sqlite3_bind_int run enable failed");
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  char *name_req = (char *)request->name().c_str();
  if (sqlite3_bind_text(stmt_update_, 2, name_req, request->name().length(), NULL) != SQLITE_OK) {
    Error("sqlite3_bind_text name:{} failed", name_req);
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  rc = sqlite3_step(stmt_update_);
  if (rc != SQLITE_DONE) {
    Error("sqlite3_step failed, name:{} rc:{}", request->name().c_str(), rc);
    if (stmt_update_ != NULL) {
      sqlite3_finalize(stmt_update_);
    }
    stmt_update_ = NULL;
    return SQLITE_EXEC_ERROR;
  }

  Info("update strategy:{} status:{} success", request->name().c_str(), request->enable() ? 1 : 0);

  sqlite3_finalize(stmt_update_);
  stmt_update_ = NULL;
  return SUCCESS_X;
}

int StrategyInfoDBSqlite::DelStrategy(const StrategyNames *request) {
  int size = request->names_size();

  //删除每个策略
  for (int i = 0; i < size; ++i) {
    if (request->names(i).size() > STRATEGY_NAME_LENGTH_MAX) return STRATEGY_NAME_TOO_LONG;

    int rc = 0;
    if (stmt_del_ == NULL) {
      std::string sql = "DELETE FROM strategy WHERE name = ?";
      rc = sqlite3_prepare_v2(db_, sql.c_str(), sql.size(), &stmt_del_, NULL);
      if (rc != SQLITE_OK) {
        if (stmt_del_ != NULL) {
          sqlite3_finalize(stmt_del_);
          stmt_del_ = NULL;
        }
        Error("sqlite3_prepare_v2 sql:{} failed.", sql.c_str());
        return SQLITE_EXEC_ERROR;
      }
    }
    sqlite3_reset(stmt_del_);

    char *name_req = (char *)request->names(i).c_str();
    if (sqlite3_bind_text(stmt_del_, 1, name_req, request->names(i).length(), NULL) != SQLITE_OK) {
      Error("sqlite3_bind_text name:{} failed", name_req);
      if (stmt_del_ != NULL) {
        sqlite3_finalize(stmt_del_);
      }
      stmt_del_ = NULL;
      return SQLITE_EXEC_ERROR;
    }
    rc = sqlite3_step(stmt_del_);
    if (rc != SQLITE_DONE) {
      Error("sqlite3_step failed, name:{} rc:{}", name_req, rc);
      if (stmt_del_ != NULL) {
        sqlite3_finalize(stmt_del_);
      }
      stmt_del_ = NULL;
      return SQLITE_EXEC_ERROR;
    }
    Info("delete strategy:{} success", request->names(i).c_str());
  }

  return SUCCESS_X;
}

}  // namespace xboard
}  // namespace xbrother
