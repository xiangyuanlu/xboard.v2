#pragma once

#include <mutex>

#include "pkg/boarddef/platform.h"

#include "internal/pkg/config/agentsconf.h"
#include "internal/pkg/config/collectconf.h"
#include "internal/app/collect/cli/grpc_cli.h"

#ifdef LIBGO
#include "third_party/libgo/libgo/coroutine.h"
#endif

namespace xbrother {
	namespace xboard {

		//接收采集代理数据的中转站，采用回调方式
		class DataTransitLocal : public IPlatform {
			public:
				DataTransitLocal();
				~DataTransitLocal();

				static DataTransitLocal * Instance() {
					static DataTransitLocal dt;
					return &dt;
				}

				void Init(IPlatform * pl, DataTransitConf * dtConf);

				bool PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) override;

				bool PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs) override;

			private:
				std::once_flag runOnce_;							//初始化标志
				IPlatform * collector_;								//采集APP，用以回调
		};

		//接收采集代理数据的中转站，采用RPC方式
		class DataTransitRemote : public IPlatform {
			public:
				DataTransitRemote();
				~DataTransitRemote();

				static DataTransitRemote * Instance() {
					static DataTransitRemote dt;
					return &dt;
				}

				void Init(IPlatform * pl, DataTransitConf * dtConf);

				bool PushValue(const SpotValue &bv, const std::vector<SpotValue> &svs) override;

				bool PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &svs) override;

			private:
				//检查连接状态
				bool checkAlive(GrpcCli * c);

			private:
				std::once_flag runOnce_;										//初始化标志
				DataTransitConf * cfg_;											//中转站配置
#ifdef LIBGO
				std::shared_ptr<co::ConnectionPool<GrpcCli>> pool_;				//rpc连接池
				co::ConnectionPool<GrpcCli>::CheckAlive checkAliveOnGetFunc_;	//获取rpc连接检查函数
				co::ConnectionPool<GrpcCli>::CheckAlive checkAliveOnPutFunc_;	//归还rpc连接检查函数
#else
				std::shared_ptr<GrpcCli> grpcCli_;								//rpc连接
#endif
		};

	} // namespace xboard
} // namespace xbrother
