#include "internal/app/tsdb/tsdb_conf_db_sqlite.h"

#include "internal/pkg/config/sqliteconf.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

#include "internal/pkg/env/env.h"
#include "configs/config_json.h"

namespace xbrother {
	namespace xboard {

		TsdbConfDBSqlite::TsdbConfDBSqlite() : db_(NULL) {
		}

		TsdbConfDBSqlite::~TsdbConfDBSqlite() {
			//关闭数据库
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
			char * errMsg = 0;
			const char * sql = "CREATE TABLE IF NOT EXISTS tsdb (" \
						  "id		TEXT	NOT NULL, " \
						  "conf		TEXT	DEFAULT '', " \
						  "PRIMARY KEY (id)" \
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
			//TSDB配置序列化
			std::string conf = xpack::json::encode(dynamicConf);

			//构造TSDB配置更新语句
			char sql[256] = {0};
			snprintf(sql, sizeof(sql),
					"REPLACE INTO tsdb " \
					"(id,conf) " \
					"VALUES ('tsdb_config','%s')",
					conf.c_str());

			//设置TSDB配置数据库
			char * errMsg = 0;
			int ret = sqlite3_exec(db_, sql, NULL, 0, &errMsg);
			if (ret != SQLITE_OK) {
				Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
				sqlite3_free(errMsg);
				return SQLITE_EXEC_ERROR;
			}

			Info("update tsdb conf:{} success", conf);
			return SUCCESS_X;
		}

		int TsdbConfDBSqlite::GetConf(StorageDynamicConf &dynamicConf) {
			//构造查询语句，TSDB配置数据库最多只有一条数据
			char sql[256] = {0};
			snprintf(sql, sizeof(sql),
					"SELECT conf " \
					"FROM tsdb WHERE id='tsdb_config' LIMIT 1");

			//TSDB配置查询
			std::string res;
			char * errMsg = 0;
			int ret = sqlite3_exec(db_, sql,
					[](void *data, int argc, char **argv, char **columnName) -> int {
						if (argc == 1) {
							std::string * res = (std::string*)data;
							*res = argv[0];

							return 0;
						} else {
							Error("sql output column size:{} is wrong", argc);
							return -1;
						}
					},
					(void*)(&res), &errMsg);
			if (ret != SQLITE_OK) {
				Error("sqlite3_exec sql:{} failed:{}", sql, errMsg);
				sqlite3_free(errMsg);
				return SQLITE_EXEC_ERROR;
			}

			//TSDB配置反序列化
			if (res.empty()) return NOT_EXIST_ERROR;
			xpack::json::decode(res, dynamicConf);
			return SUCCESS_X;
		}

	} // namespace xboard
} // namespace xbrother

