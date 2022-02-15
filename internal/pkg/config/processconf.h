#pragma once

#include <string>

#include "internal/pkg/config/threadpoolconf.h"

namespace xbrother {

	//处理器配置
	struct ProcessMgrConf {
		std::string processors;					//处理器描述文件
		std::string plugin_path;				//处理器所在目录

		XPACK(O(processors,plugin_path));
	};

	//Process服务配置，对应process.json
	struct ProcessConf {
		ProcessMgrConf processor_manager;
		ThreadPoolConf threadPool;

		XPACK(O(processor_manager,threadPool));
	};

} // namespace xbrother
