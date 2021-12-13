#pragma once

#include "appmgr.h"

#include "internal/pkg/config/xboardconf.h"
#include "internal/app/api/http_api_app.h"
#include "internal/app/collect/collect_app.h"
#include "internal/app/strategy/strategy_app.h"
#include "internal/app/tsdb/xtsdb_app.h"
#include "internal/app/north/north_app.h"
#include "internal/app/grpc/grpc_app.h"

namespace xbrother {
	namespace xboard {

		class AppManager : public IAppContext {
			public:
				AppManager() {}
				~AppManager() {}

				//初始化各个App
				bool Init(const std::shared_ptr<XBoardConf> &cfg);

				//启动各个App
				bool Start();

				//停止各个App
				bool Stop();

				//获取配置
				std::shared_ptr<XBoardConf> GetXboardConf() {return cfg_;}

				//获取策略应用
				std::shared_ptr<StrategyApp> GetStrategyApp() {return strategy_app_;}

				//获取采集应用
				std::shared_ptr<CollectApp> GetCollectApp() {return collect_app_;}

				//获取API引用
				std::shared_ptr<HttpApiApp> GetHttpApiApp() {return api_app_;}

				//获取北向应用
				std::shared_ptr<NorthApp> GetNorthApp() {return north_app_;}

				//获取TSDB应用
				std::shared_ptr<TsdbApp> GetTsdbApp() {return tsdb_app_;}

				//获取grpc应用
				std::shared_ptr<GrpcApp> GetGrpcApp() {return grpc_app_;}

			private:
				std::shared_ptr<StrategyApp> strategy_app_;
				std::shared_ptr<CollectApp> collect_app_;
				std::shared_ptr<HttpApiApp> api_app_;
				std::shared_ptr<NorthApp> north_app_;
				std::shared_ptr<TsdbApp> tsdb_app_;
				std::shared_ptr<GrpcApp> grpc_app_;
				std::shared_ptr<XBoardConf> cfg_;
		};

	} //xboard
} //xbrother

