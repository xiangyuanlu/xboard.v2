#pragma once

#include <memory>

#include "internal/app/tsdb/tsdb_conf_db.h"

namespace xbrother {
	namespace xboard {

		class TsdbConfDBHelper {
			public:
				TsdbConfDBHelper() {}

				~TsdbConfDBHelper() {}

				static TsdbConfDBHelper * GetInstance() { return g_pTsdbConfDBHelper; }

				//根据参数初始化北向选项数据库
				int Init(const ConfDBConf *dbConf);

				//获取TSDB配置数据库
				const std::shared_ptr<ITsdbConfDB> &GetConfDB() const { return confDB_; }

			private:
				static TsdbConfDBHelper * g_pTsdbConfDBHelper;		//helper单例
				std::shared_ptr<ITsdbConfDB> confDB_;				//配置数据库
		};

	} // namespace xboard
} // namespace xbrother

