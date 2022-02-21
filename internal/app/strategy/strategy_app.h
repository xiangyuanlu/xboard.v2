#pragma once

#include <thread>

#include "internal/app/app.h"
#include "internal/pkg/proto/strategy/strategy.pb.h"
#include "internal/pkg/config/strategyconf.h"

using google::protobuf::Empty;
using internal::pkg::proto::strategy::GetStrategyListReq;
using internal::pkg::proto::strategy::GetStrategyListResp;
using internal::pkg::proto::strategy::StrategyName;
using internal::pkg::proto::strategy::StrategyNames;
using internal::pkg::proto::strategy::StrategyContent;
using internal::pkg::proto::strategy::PostStrategyStatusReq;
using internal::pkg::proto::strategy::PostStrategyRunResp;

namespace xbrother {
	namespace xboard {

		class StrategyApp : public IApp {
			public:
				StrategyApp();

				~StrategyApp() override;

				static StrategyApp * GetInstance();

				int Init(IAppContext * cfg) override;

				int Start() override;

				int Stop() override;

				std::string GetName() override;

				std::string GetVersion() override;

			public:
				//RPC接口
				int GetStrategyList(const GetStrategyListReq* request, GetStrategyListResp* response);
				int GetStrategyContent(const StrategyName* request, StrategyContent* response);
				int PostStrategyContent(const StrategyContent* request, Empty* response);
				int DelStrategy(const StrategyNames* request, Empty* response);
				int PostStrategyStatus(const PostStrategyStatusReq* request, Empty* response);
				int PostStrategyRun(const StrategyName* request, PostStrategyRunResp* response);

			private:
				//周期刷新数据库函数
				void flushInfoDBFunc();

			private:
				static StrategyApp * g_pStrategyApp;							//策略服务单例
				std::atomic<bool> isStarted;									//服务启动标志
				std::shared_ptr<StrategyConf> cfg_;								//服务配置
				std::atomic<bool> flushInfoDBThreadStatus_;						//周期刷新数据库线程状态
				std::thread flushInfoDBThread_;									//周期刷新数据库线程
				time_t lastFlushTime_;											//上一次刷新数据库时间
		};

#ifdef __cplusplus
		extern "C" {
#endif
			IApp * CreateApp();
#ifdef __cplusplus
		}
#endif

	} //namespace xboard
} //namespace xbrother
