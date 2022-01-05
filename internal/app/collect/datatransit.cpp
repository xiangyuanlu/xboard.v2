#include "datatransit.h"

#include "internal/pkg/error/error_code.h"
#include "internal/app/grpc/grpc_cli.h"

#include "pkg/util/log/log.h"

namespace xbrother {
	namespace xboard {

		DataTransitLocal::DataTransitLocal() {

		}

		DataTransitLocal::~DataTransitLocal() {

		}

		void DataTransitLocal::Init(IPlatform * pl, DataTransitConf * dtConf) {
			std::call_once(runOnce_, [=] {
					collector_ = pl;
					});
		}

		bool DataTransitLocal::PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) {
			//回调平台接口
			return collector_->PushValue(bv, svs);
		}

		bool DataTransitLocal::PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs) {
			//回调平台接口
			return pl_->PullValue(ids, svs);
		}

		DataTransitRemote::DataTransitRemote() {

		}

		DataTransitRemote::~DataTransitRemote() {

		}

		void DataTransitRemote::Init(IPlatform * pl, DataTransitConf * dtConf) {
			//创建rpc连接池
			std::call_once(runOnce_, [=] {
					cfg_ = dtConf;
					pool_ = std::make_shared<co::ConnectionPool<GrpcCli>>(
							[] { return new GrpcCli(cfg_->remote.ip, cfg_->remote.port); },
							NULL,
							cfg_->remote.maxConnection,
							cfg_->remote.maxIdleConnection);
					pool_->Reserve(cfg_->remote.reserveConnection);
					});
		}

		bool DataTransitRemote::PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) {
			if (pool_ == nullptr) {
				Error("create connection pool failed:{}", getErrMsg(MEMORY_FULL_ERROR));
				return false;
			}

			//获取一个连接，等待一段时间，如果没有可用则返回空指针
			auto connPtr = pool_->Get(
					std::chrono::milliseconds(cfg_->remote.getConnectionTimeout),
					cfg_->remote.checkAliveOnGet ? checkAlive : NULL,
					cfg_->remote.checkAliveOnPut ? checkAlive : NULL);
			if (connPtr == nullptr) {
				Error("get conncetion failed:{}", getErrMsg(DATATRANSIT_RPC_FULL_ERROR));
				return false;
			}

			//主动归还连接
			co_defer [&] {
				connPtr->reset();
			};

			//向rpc服务器推送测点数据
			int ret = connPtr->PushValue(bv, svs);
			if (ret != SUCCESS_X) {
				Error("PushValue failed:{}", getErrMsg(ret));
				return false;
			}
			return true;
		}

		bool DataTransitRemote::PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs) {
			if (pool_ == nullptr) {
				Error("create connection pool failed:{}", getErrMsg(MEMORY_FULL_ERROR));
				return false;
			}

			//获取一个连接，等待一段时间，如果没有可用则返回空指针
			auto connPtr = pool_->Get(
					std::chrono::milliseconds(cfg_->remote.getConnectionTimeout),
					cfg_->remote.checkAliveOnGet ? checkAlive : NULL,
					cfg_->remote.checkAliveOnPut ? checkAlive : NULL);
			if (connPtr == nullptr) {
				Error("get conncetion failed:{}", getErrMsg(DATATRANSIT_RPC_FULL_ERROR));
				return false;
			}

			//主动归还连接
			co_defer [&] {
				connPtr->reset();
			};

			//向rpc服务器拉取测点数据
			int ret = connPtr->PullValue(ids, svs);
			if (ret != SUCCESS_X) {
				Error("PullValue failed:{}", getErrMsg(ret));
				return false;
			}
			return true;
		}

		bool DataTransitRemote::checkAlive(GrpcCli * c) {
			return c->IsAlive();
		}

	} // namespace xboard
} // namespace xbrother
