#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//处理器配置
	struct ProcessMgrConf {
		std::string processors;					//处理器描述文件
		std::string plugin_path;				//处理器所在目录

		XPACK(O(processors,plugin_path));
	};

	//线程池配置
	struct ThreadPoolConf {
		int maxCoroutineCount;					//最大协程数
		int minThreadNumber;					//最小系统线程数
		int maxThreadNumber;					//最大系统线程数

		XPACK(O(maxCoroutineCount,minThreadNumber,maxThreadNumber));
	};

	//Process服务配置，对应process.json
	struct ProcessConf {
		ProcessMgrConf processor_manager;
		ThreadPoolConf threadPool;

		XPACK(O(processor_manager,threadPool));
	};

} // namespace xbrother
