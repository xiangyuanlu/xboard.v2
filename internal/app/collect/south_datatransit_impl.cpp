#include "internal/app/collect/south_datatransit_impl.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		SouthDataTransitLocal::SouthDataTransitLocal() : collector_(nullptr) {
		}

		SouthDataTransitLocal::~SouthDataTransitLocal() {
		}

		void SouthDataTransitLocal::Init(ISouthPlatform * pl, DataTransitConf * dtConf) {
			std::call_once(runOnce_, [=] {
					collector_ = pl;
					});
		}

		bool SouthDataTransitLocal::PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) {
			//回调平台接口
			return collector_->PushValue(bv, svs);
		}

		bool SouthDataTransitLocal::PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs) {
			//回调平台接口
			return collector_->PullValue(ids, svs);
		}

		SouthDataTransitRemote::SouthDataTransitRemote() : cfg_(nullptr) {
		}

		SouthDataTransitRemote::~SouthDataTransitRemote() {
		}

		void SouthDataTransitRemote::Init(ISouthPlatform * pl, DataTransitConf * dtConf) {
			//准备参数并创建rpc连接池
			std::call_once(runOnce_, [&] {
					cfg_ = dtConf;
#ifdef LIBGO
					pool_ = std::make_shared<co::ConnectionPool<CollectGrpcCli>>(
							[=] { return new CollectGrpcCli(cfg_->remote.ip, cfg_->remote.port); },
							nullptr,
							cfg_->remote.maxConnection,
							cfg_->remote.maxIdleConnection);
					pool_->Reserve(cfg_->remote.reserveConnection);
					if (cfg_->remote.checkAliveOnGet) checkAliveOnGetFunc_ = std::bind(&SouthDataTransitRemote::checkAlive, this, std::placeholders::_1);
					if (cfg_->remote.checkAliveOnPut) checkAliveOnPutFunc_ = std::bind(&SouthDataTransitRemote::checkAlive, this, std::placeholders::_1);
#else
					grpcCli_ = std::make_shared<CollectGrpcCli>(cfg_->remote.ip, cfg_->remote.port);
#endif
					});
		}

		bool SouthDataTransitRemote::PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) {
#ifdef LIBGO
			if (pool_ == nullptr) {
#else
			if (grpcCli_ == nullptr) {
#endif
				Error("create connection failed:{}", getErrMsg(MEMORY_FULL_ERROR));
				return false;
			}

#ifdef LIBGO
			//获取一个连接，等待一段时间，如果没有可用则返回空指针
			auto connPtr = pool_->Get(
					std::chrono::milliseconds(cfg_->remote.getConnectionTimeout),
					checkAliveOnGetFunc_, checkAliveOnPutFunc_);
			if (connPtr == nullptr) {
				Error("get conncetion failed:{}", getErrMsg(DATATRANSIT_RPC_FULL_ERROR));
				return false;
			}

			//主动归还连接
			co_defer [&] {
				connPtr.reset();
			};

			//向rpc服务器推送测点数据
			int ret = connPtr->PushValue(bv, svs);
#else
			int ret = grpcCli_->PushValue(bv, svs);
#endif
			if (ret != SUCCESS_X) {
				Error("PushValue failed:{}", getErrMsg(ret));
				return false;
			}
			return true;
		}

		bool SouthDataTransitRemote::PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs) {
#ifdef LIBGO
			if (pool_ == nullptr) {
#else
			if (grpcCli_ == nullptr) {
#endif
				Error("create connection failed:{}", getErrMsg(MEMORY_FULL_ERROR));
				return false;
			}

#ifdef LIBGO
			//获取一个连接，等待一段时间，如果没有可用则返回空指针
			auto connPtr = pool_->Get(
					std::chrono::milliseconds(cfg_->remote.getConnectionTimeout),
					checkAliveOnGetFunc_, checkAliveOnPutFunc_);
			if (connPtr == nullptr) {
				Error("get conncetion failed:{}", getErrMsg(DATATRANSIT_RPC_FULL_ERROR));
				return false;
			}

			//主动归还连接
			co_defer [&] {
				connPtr.reset();
			};

			//向rpc服务器拉取测点数据
			int ret = connPtr->PullValue(ids, svs);
#else
			int ret = grpcCli_->PullValue(ids, svs);
#endif
			if (ret != SUCCESS_X) {
				Error("PullValue failed:{}", getErrMsg(ret));
				return false;
			}
			return true;
		}

		bool SouthDataTransitRemote::checkAlive(CollectGrpcCli * c) {
			return c->IsAlive();
		}

	} // namespace xboard
} // namespace xbrother
