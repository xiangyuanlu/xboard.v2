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

	//数据队列配置
	struct QueueConf {
		std::string name;						//队列名
		std::string type;						//队列类型（chan）
		int capacity;							//队列容量
		std::vector<std::string> processors;	//队列处理器

		XPACK(O(name,type,capacity,processors));
	};

	//Process服务配置，对应process.json
	struct ProcessConf {
		ProcessMgrConf processor_manager;
		ThreadPoolConf threadPool;
		std::vector<QueueConf> queues;

		XPACK(O(processor_manager,threadPool,queues));
	};

} // namespace xbrother
