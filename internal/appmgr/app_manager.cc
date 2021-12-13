#include "app_manager.h"
#include "pkg/util/log/log.h"
#include "third_party/libgo/libgo/coroutine.h"

namespace xbrother {
	namespace xboard {

		bool AppManager::Init(const std::shared_ptr<xbrother::XBoardConf> &cfg) {
			//初始化策略
			strategy_app_ = std::make_shared<StrategyApp>();
			if (!strategy_app_->Init(cfg->strategy)) {
				Errorf("strategy init failed");
				return false;
			}

			//初始化采集
			collect_app_ = std::make_shared<CollectApp>();
			if (!collect_app_->Init(cfg->collect)) {
				Errorf("collect init failed");
				return false;
			}

			//初始化API
			api_app_ = std::make_shared<HttpApiApp>();
			if (!api_app_->Init(cfg->api)) {
				Errorf("api init failed");
				return false;
			}

			//初始化北向
			north_app_ = std::make_shared<NorthApp>();
			if (!north_app_->Init(cfg->north)) {
				Errorf("north init failed");
				return false;
			}

			//初始化TSDB
			tsdb_app_ = std::make_shared<TsdbApp>();
			if (!tsdb_app_->Init(cfg->tsdb)) {
				Errorf("xtsdb init failed");
				return false;
			}

			//初始化grpc
			grpc_app_ = std::make_shared<GrpcApp>();
			if (!grpc_app_->Init(cfg->grpc)) {
				Errorf("xtsdb init failed");
				return false;
			}

			cfg_ = cfg;
			return true;
		}

		bool AppManager::Start() {
			//启动策略
			if (!strategy_app_->Start()) {
				Errorf("strategy start failed");
				return false;
			}

			//启动采集
			if (!collect_app_->Start()) {
				Errorf("collect start failed");
				return false;
			}

			//启动API
			if (!api_app_->Start()) {
				Errorf("api start failed");
				return false;
			}

			//启动北向
			if (!north_app_->Start()) {
				Errorf("north start failed");
				return false;
			}

			//启动TSDB
			if (!xtsdb_app_->Start()) {
				Errorf("xtsdb start failed");
				return false;
			}

			//启动grpc
			if (!grpc_app_->Start()) {
				Errorf("grpc start failed");
				return false;
			}

			//启动协程调度
			co_sched.Start(cfg_->minThreadNumber, cfg_->maxThreadNumber);
			return true;
		}

		bool AppManager::Stop() {
			bool ret = true;

			//停止策略
			if (!strategy_app_->Stop()) {
				Errorf("strategy stop failed");
				ret = false;
			}

			//停止采集
			if (!collect_app_->Stop()) {
				Errorf("collect stop failed");
				ret = false;
			}

			//停止API
			if (!api_app_->Stop()) {
				Errorf("api stop failed");
				ret = false;
			}

			//停止北向
			if (!north_app_->Stop()) {
				Errorf("north stop failed");
				ret = false;
			}

			//停止TSDB
			if (!xtsdb_app_->Stop()) {
				Errorf("xtsdb stop failed");
				ret = false;
			}

			//停止grpc
			if (!grpc_app_->Stop()) {
				Errorf("grpc stop failed");
				ret = false;
			}

			//停止协程调度
			co_sched.Stop();
			return ret;
		}

	} //xboard
} //xbrother
