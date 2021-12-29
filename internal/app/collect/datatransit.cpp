#include "datatransit.h"

#include "internal/pkg/error/error_code.h"
#include "internal/app/grpc/grpc_cli.h"

#include "pkg/util/log/log.h"

namespace xbrother {
	namespace xboard {

		DataTransitByChan::DataTransitByChan() {

		}

		DataTransitByChan::~DataTransitByChan() {

		}

		void DataTransitByChan::Init(AgentConf * aConf, DataTransitConf * dtConf) {
			//创建有缓冲的channel
			std::call_once(runOnce_, [=] {
					chan_ = std::make_shared<co_chan<SpotValue>>(dtConf->chan.capacity);
					});
		}

		bool DataTransitByChan::PushValue(const std::vector<SpotValue> &values) {
			if (chan_ == nullptr) {
				Error("create channel failed:{}", getErrMsg(MEMORY_FULL_ERROR));
				return false;
			}

			//存在大量内存拷贝及碎片，待优化
			bool pushRet = false;
			for (auto & value : values) {
				pushRet = chan_->TryPush(value);
				if (!pushRet) {
					Error("PushValue TryPush failed:{}", getErrMsg(DATATRANSIT_CHAN_FULL_ERROR));
					return false;
				}
			}
			return true;
		}

		DataTransitByRpc::DataTransitByRpc() {

		}

		DataTransitByRpc::~DataTransitByRpc() {

		}

		void DataTransitByRpc::Init(AgentConf * aConf, DataTransitConf * dtConf) {
			//创建rpc连接池
			std::call_once(runOnce_, [=] {
					cfg_ = dtConf;
					pool_ = std::make_shared<co::ConnectionPool<GrpcCli>>(
							[] { return new GrpcCli(cfg_->rpc.ip, cfg_->rpc.port); },
							NULL,
							cfg_->rpc.maxConnection,
							cfg_->rpc.maxIdleConnection);
					pool_->Reserve(cfg_->rpc.reserveConnection);
					});
		}

		bool DataTransitByRpc::PushValue(const std::vector<SpotValue> &values) {
			if (pool_ == nullptr) {
				Error("create connection pool failed:{}", getErrMsg(MEMORY_FULL_ERROR));
				return false;
			}

			auto checkAlive = [] (GrpcCli * c) -> bool {
				return c->IsAlive();
			};

			//获取一个连接，等待一段时间，如果没有可用则返回空指针
			auto connPtr = pool_->Get(
					std::chrono::milliseconds(cfg_->rpc.getConnectionTimeout),
					cfg_->rpc.checkAliveOnGet ? checkAlive : NULL,
					cfg_->rpc.checkAliveOnPut ? checkAlive : NULL);
			if (connPtr == nullptr) {
				Error("get conncetion failed:{}", getErrMsg(DATATRANSIT_RPC_FULL_ERROR));
				return false;
			}

			//主动归还连接
			co_defer [&] {
				connPtr->reset();
			};

			//向rpc服务器推送测点数据
			int ret = connPtr->PushValue(values);
			if (ret != SUCCESS_X) {
				Error("PushValue failed:{}", getErrMsg(ret));
				return false;
			}
			return true;
		}

		IPlatform * GetDataTransitInstance(AgentConf * aConf, DataTransitConf * dtConf) {
			//local对应采集代理为so的形态
			//remote对应采集代理为子进程的形态
			if (aConf->path == "local") {
				DataTransitByChan & dt = DataTransitByChan::Instance();
				dt.Init(aConf, dtConf);
				return &dt;
			} else if (aConf->path == "remote") {
				DataTransitByRpc & dt = DataTransitByRpc::Instance();
				dt.Init(aConf, dtConf);
				return &dt;
			} else {
				return nullptr;
			}
		}

	} // namespace xboard
} // namespace xbrother
