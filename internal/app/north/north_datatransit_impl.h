#pragma once

#include <mutex>

#include "pkg/boarddef/platform.h"

#include "internal/pkg/config/datatransitconf.h"
#include "internal/app/north/cli/grpc_cli.h"

namespace xbrother {
	namespace xboard {

		//接收北向代理数据的中转站，采用回调方式
		class NorthDataTransitLocal : public INorthPlatform {
			public:
				NorthDataTransitLocal();
				~NorthDataTransitLocal();

				static NorthDataTransitLocal * Instance() {
					static NorthDataTransitLocal dt;
					return &dt;
				}

				void Init(INorthPlatform * pl, DataTransitConf * dtConf);

				int GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) override;

				int Control(const std::string &board_id, const std::string &spot_id,
						const std::variant<int64_t, double, std::string> &value) override;

			private:
				std::once_flag runOnce_;									//初始化标志
				INorthPlatform * north_;									//北向APP，用以回调
		};

		//接收北向代理数据的中转站，采用RPC方式
		class NorthDataTransitRemote : public INorthPlatform {
			public:
				NorthDataTransitRemote();
				~NorthDataTransitRemote();

				static NorthDataTransitRemote * Instance() {
					static NorthDataTransitRemote dt;
					return &dt;
				}

				void Init(INorthPlatform * pl, DataTransitConf * dtConf);

				int GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) override;

				int Control(const std::string &board_id, const std::string &spot_id,
						const std::variant<int64_t, double, std::string> &value) override;

			private:
				//检查连接状态
				bool checkAlive(NorthGrpcCli * c);

			private:
				std::once_flag runOnce_;									//初始化标志
				DataTransitConf * cfg_;										//中转站配置
				std::shared_ptr<NorthGrpcCli> grpcCli_;						//rpc连接
		};

	} // namespace xboard
} // namespace xbrother
