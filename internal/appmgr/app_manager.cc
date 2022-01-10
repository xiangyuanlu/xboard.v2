#include "app_manager.h"

#include "pkg/util/log/log.h"

namespace xbrother {
	namespace xboard {

		bool AppManager::Init(const std::shared_ptr<xbrother::XBoardConf> &cfg) {
			cfg_ = cfg;

			//初始化策略
			//if (cfg_->strategy.enable) {
			//	strategy_app_ = std::make_shared<StrategyApp>();
			//	if (!strategy_app_->Init(this)) {
			//		Errorf("strategy init failed");
			//		return false;
			//	}
			//}

			//初始化采集
			if (cfg_->collect.enable) {
				collect_app_ = std::make_shared<CollectApp>();
				if (!collect_app_->Init(this)) {
					Errorf("collect init failed");
					return false;
				}
			}

			//初始化API
			if (cfg_->api.enable) {
				api_app_ = std::make_shared<HttpApiApp>();
				if (!api_app_->Init(this)) {
					Errorf("api init failed");
					return false;
				}
			}

			//初始化北向
			//if (cfg_->north.enable) {
			//	north_app_ = std::make_shared<NorthApp>();
			//	if (!north_app_->Init(this)) {
			//		Errorf("north init failed");
			//		return false;
			//	}
			//}

			//初始化TSDB
			//if (cfg_->tsdb.enable) {
			//	tsdb_app_ = std::make_shared<TsdbApp>();
			//	if (!tsdb_app_->Init(this)) {
			//		Errorf("xtsdb init failed");
			//		return false;
			//	}
			//}

			//初始化grpc
			if (cfg_->grpc.enable) {
				grpc_app_ = std::make_shared<GrpcApp>();
				if (!grpc_app_->Init(this)) {
					Errorf("xtsdb init failed");
					return false;
				}
			}

			//初始化处理器
			if (cfg_->process.enable) {
				process_app_ = std::make_shared<ProcessApp>();
				if (!process_app_->Init(this)) {
					Errorf("process init failed");
					return false;
				}
			}

			return true;
		}

		bool AppManager::Start() {
			//启动策略
			//if (cfg_->strategy.enable) {
			//	if (!strategy_app_->Start()) {
			//		Errorf("strategy start failed");
			//		return false;
			//	}
			//}

			//启动采集
			if (cfg_->collect.enable) {
				if (!collect_app_->Start()) {
					Errorf("collect start failed");
					return false;
				}
			}

			//启动API
			if (cfg_->api.enable) {
				if (!api_app_->Start()) {
					Errorf("api start failed");
					return false;
				}
			}

			//启动北向
			//if (cfg_->north.enable) {
			//	if (!north_app_->Start()) {
			//		Errorf("north start failed");
			//		return false;
			//	}
			//}

			//启动TSDB
			//if (cfg_->tsdb.enable) {
			//	if (!tsdb_app_->Start()) {
			//		Errorf("xtsdb start failed");
			//		return false;
			//	}
			//}

			//启动grpc
			if (cfg_->grpc.enable) {
				if (!grpc_app_->Start()) {
					Errorf("grpc start failed");
					return false;
				}
			}

			//启动处理器
			if (cfg_->process.enable) {
				if (!process_app_->Start()) {
					Errorf("process start failed");
					return false;
				}
			}

			//AppMgr线程阻塞，待业务停止后唤醒
			std::unique_lock<std::mutex> lck(mtx_);
			while(!flag_) cv_.wait(lck);
			Info("AppMgr thread exit");
			return true;
		}

		bool AppManager::Stop() {
			bool ret = true;

			//停止策略
			//if (cfg_->strategy.enable) {
			//	if (!strategy_app_->Stop()) {
			//		Errorf("strategy stop failed");
			//		ret = false;
			//	}
			//}

			//停止采集
			if (cfg_->collect.enable) {
				if (!collect_app_->Stop()) {
					Errorf("collect stop failed");
					ret = false;
				}
			}

			//停止API
			if (cfg_->api.enable) {
				if (!api_app_->Stop()) {
					Errorf("api stop failed");
					ret = false;
				}
			}

			//停止北向
			//if (cfg_->north.enable) {
			//	if (!north_app_->Stop()) {
			//		Errorf("north stop failed");
			//		ret = false;
			//	}
			//}

			//停止TSDB
			//if (cfg_->tsdb.enable) {
			//	if (!tsdb_app_->Stop()) {
			//		Errorf("xtsdb stop failed");
			//		ret = false;
			//	}
			//}

			//停止grpc
			if (cfg_->grpc.enable) {
				if (!grpc_app_->Stop()) {
					Errorf("grpc stop failed");
					ret = false;
				}
			}

			//停止处理器
			if (cfg_->process.enable) {
				if (!process_app_->Stop()) {
					Errorf("process stop failed");
					ret = false;
				}
			}

			//业务停止，唤醒AppMgr线程退出
			std::unique_lock<std::mutex> lck(mtx_);
			flag_ = true;
			cv_.notify_all();
			return ret;
		}

	} //xboard
} //xbrother
