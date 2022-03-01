#include "internal/app/tsdb/tsdb_conf_db_helper.h"
#include "internal/app/tsdb/tsdb_conf_db_mdbx.h"
#include "internal/app/tsdb/tsdb_conf_db_sqlite.h"

#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		TsdbConfDBHelper * TsdbConfDBHelper::g_pTsdbConfDBHelper = new TsdbConfDBHelper;

		int TsdbConfDBHelper::Init(const ConfDBConf *dbConf) {
			//根据需要扩展更多的存储引擎
			if (dbConf->name == "sqlite") {
				confDB_ = std::make_shared<TsdbConfDBSqlite>();
			//} else if (dbConf->name == "mdbx") {
			//	confDB_ = std::make_shared<TsdbConfDBMdbx>();
			//} else if (dbConf->name == "mysql") {
			//	confDB_ = std::make_shared<TsdbConfDBMysql>();
			//} else if (dbConf->name == "mongodb") {
			//	confDB_ = std::make_shared<TsdbConfDBMongodb>();
			} else {
				return PARAMS_ERROR;
			}

			return confDB_->Init(dbConf->conf);
		}

	} // namespace xboard
} // namespace xbrother
