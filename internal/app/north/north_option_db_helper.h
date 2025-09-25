#pragma once

#include <memory>

#include "internal/pkg/config/northconf.h"
#include "internal/app/north/north_option_db.h"

namespace xbrother {
	namespace xboard {

		class NorthOptionDBHelper {
			public:
				NorthOptionDBHelper() {}

				~NorthOptionDBHelper() {}

				static NorthOptionDBHelper * GetInstance() { return g_pNorthOptionDBHelper; }

				//根据参数初始化北向选项数据库
				int Init(const OptionDBConf *dbConf);

				//获取北向选项数据库
				const std::shared_ptr<INorthOptionDB> &GetOptionDB() const { return optionDB_; }
				const std::shared_ptr<INorthOptionDB> &GetOptionDB2() const { return optionDB2_; }

			private:
				static NorthOptionDBHelper * g_pNorthOptionDBHelper;	//helper单例
				std::shared_ptr<INorthOptionDB> optionDB_;				//选项数据库
				std::shared_ptr<INorthOptionDB> optionDB2_ = nullptr;
		};

	} // namespace xboard
} // namespace xbrother

