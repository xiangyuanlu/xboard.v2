#pragma once

#include <vector>
#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//一个处理器配置
	struct ProcessorConf {
		std::string name;					//处理器名称
		std::string desc;					//处理器描述
		std::string plugin;					//处理器插件文件
		std::string version;				//处理器版本
		int64_t updated_at;					//最后一次更新时间
		std::string path;					//插件访问方式

		XPACK(O(name,desc,plugin,version,updated_at,path));
	};

	//一组处理器配置，对应processors.json
	struct ProcessorsConf {
		std::vector<ProcessorConf> processors;

		XPACK(O(processors));
	};

} // namespace xbrother
