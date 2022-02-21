#include "internal/app/strategy/strategy_info_db_helper.h"
#include "internal/app/strategy/strategy_info_db_sqlite.h"

#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		StrategyInfoDBHelper * StrategyInfoDBHelper::g_pStrategyInfoDBHelper = new StrategyInfoDBHelper;

		int StrategyInfoDBHelper::Init(const InfoDBConf *dbConf) {
			//根据需要扩展更多的存储引擎
			if (dbConf->name == "sqlite") {
				infoDB_ = std::make_shared<StrategyInfoDBSqlite>();
			//} else if (dbConf->name == "mysql") {
			//	infoDB_ = std::make_shared<StrategyInfoDBMysql>();
			} else {
				return PARAMS_ERROR;
			}

			return infoDB_->Init(dbConf->conf);
		}

	} // namespace xboard
} // namespace xbrother
