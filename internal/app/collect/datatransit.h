#pragma once

#include <mutex>

#include "pkg/boarddef/platform.h"

#include "internal/pkg/config/agentsconf.h"

#include "third_party/libgo/libgo/coroutine.h"

namespace xbrother {
	namespace xboard {

		//接收采集代理数据的中转站，采用Chan方式
		class DataTransitByChan : public IPlatform {
			public:
				DataTransitByChan();
				~DataTransitByChan();

				static DataTransitByChan &Instance() {
					static DataTransitByChan dt;
					return dt;
				}

				void Init(AgentConf * conf, DataTransitConf * dtConf);

				bool PushValue(const std::vector<SpotValue> &values) override;

			private:
				std::once_flag runOnce_;							//初始化标志
				std::shared_ptr<co_chan<SpotValue>> chan_;			//有缓冲channel
		};

		//接收采集代理数据的中转站，采用RPC方式
		class DataTransitByRpc : public IPlatform {
			public:
				DataTransitByRpc();
				~DataTransitByRpc();

				static DataTransitByRpc &Instance() {
					static DataTransitByRpc dt;
					return dt;
				}

				void Init(AgentConf * conf, DataTransitConf * dtConf);

				bool PushValue(const std::vector<SpotValue> &values) override;

			private:
				std::once_flag runOnce_;										//初始化标志
				DataTransitConf * cfg_;											//中转站配置
				std::shared_ptr<co::ConnectionPool<XboardRpcConnection>> pool_;	//rpc连接池
		};


		//根据采集代理配置创建数据中转站单例并初始化
		IPlatform * GetDataTransitInstance(AgentConf * aConf, DataTransitConf * dtConf);

	} // namespace xboard
} // namespace xbrother
