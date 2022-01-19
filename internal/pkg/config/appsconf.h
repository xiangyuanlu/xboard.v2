#pragma once

#include <vector>
#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//一个APP配置
	struct AppConf {
		std::string name;					//APP名称
		std::string desc;					//APP描述
		std::string plugin;					//APP插件文件
		std::string version;				//APP版本
		int64_t updated_at;					//最后一次更新时间
		bool enable;						//是否启用
		std::string path;					//插件访问方式
		std::string deps;					//依赖的APP
		std::string conf;					//APP配置文件

		XPACK(O(name,desc,plugin,version,updated_at,enable,path,deps,conf));
	};

	//一组APP配置，对应apps.json
	struct AppsConf {
		std::vector<AppConf> apps;

		XPACK(O(apps));
	};

} // namespace xbrother
