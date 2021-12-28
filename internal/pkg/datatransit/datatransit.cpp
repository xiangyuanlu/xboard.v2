#include "datatransit.h"


namespace xbrother {
	namespace xboard {

		DataTransitByChan::DataTransitByChan() {
		
		}

		DataTransitByChan::~DataTransitByChan() {
		
		}

		void DataTransitByChan::Init(AgentConf * aConf, DataTransitConf * dtConf) {
			//仅初始化一次
			std::call_once(flag, [=]{
				
			});
		}

		bool DataTransitByChan::PushValue(const std::vector<SpotValue> &values) {
			//内存拷贝&&内存碎片
		
		}

		DataTransitByRpc::DataTransitByRpc() {
		
		}

		DataTransitByRpc::~DataTransitByRpc() {
		
		}

		void DataTransitByRpc::Init(AgentConf * aConf, DataTransitConf * dtConf) {
			//仅初始化一次
			std::call_once(flag, [] {
					
					});
		}

		bool DataTransitByRpc::PushValue(const std::vector<SpotValue> &values) {
		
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
