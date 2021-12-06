#ifndef XBOARD_APP_MANAGER_H
#define XBOARD_APP_MANAGER_H

#include "internal/pkg/config/config.h"
#include "internal/app/api/http_api_app.h"
#include "internal/app/collect/collect_app.h"
#include "internal/app/strategy/strategy_app.h"
#include "internal/app/tsdb/xtsdb_app.h"
#include "Internal/app/north/north_app.h"

namespace xbrother {
	namespace xboard {

		class AppManager {
			public:
				AppManager() {}
				~AppManager() {}

				//初始化各个App
				bool Init(const std::shared_ptr<XBoardConf> &cfg);

				//启动各个App
				bool Start();

				//停止各个App
				bool Stop();

			private:
				StrategyApp strategy_app_;
				CollectApp collect_app_;
				HttpApiApp api_app_;
				NorthAPP north_app_;
				XtsdApp xtsdb_app_;
				std::shared_ptr<XBoardConf> cfg_;
		};

	} //xboard
} //xbrother

#endif //XBOARD_APP_MANAGER_H
