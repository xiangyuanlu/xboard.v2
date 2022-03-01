#include "internal/app/north/north_option_db_helper.h"
#include "internal/app/north/north_option_db_mdbx.h"
#include "internal/app/north/north_option_db_sqlite.h"

#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		NorthOptionDBHelper * NorthOptionDBHelper::g_pNorthOptionDBHelper = new NorthOptionDBHelper;

		int NorthOptionDBHelper::Init(const OptionDBConf *dbConf) {
			//根据需要扩展更多的存储引擎
			if (dbConf->name == "sqlite") {
				optionDB_ = std::make_shared<NorthOptionDBSqlite>();
			//} else if (dbConf->name == "mdbx") {
			//	optionDB_ = std::make_shared<NorthOptionDBMdbx>();
			//} else if (dbConf->name == "mysql") {
			//	optionDB_ = std::make_shared<NorthOptionDBMysql>();
			//} else if (dbConf->name == "mongodb") {
			//	optionDB_ = std::make_shared<NorthOptionDBMongodb>();
			} else {
				return PARAMS_ERROR;
			}

			return optionDB_->Init(dbConf->conf);
		}

	} // namespace xboard
} // namespace xbrother
