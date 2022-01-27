#pragma once

#include <vector>
#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//一个北向代理配置
	struct NorthorConf {
		std::string name;					//北向代理名称
		std::string desc;					//北向代理描述
		std::string plugin;					//北向代理插件文件
		std::string version;				//北向代理版本
		int64_t updated_at;					//最后一次更新时间
		std::vector<std::string> protocols;	//协议种类
		std::string path;					//访问途径，local对应so，remote对应子进程

		XPACK(O(name,desc,plugin,version,updated_at,protocols,path));
	};

	//一组北向代理配置，对应norths.json
	struct NorthorsConf {
		std::vector<NorthorConf> norths;

		XPACK(O(norths));
	};

} // namespace xbrother
