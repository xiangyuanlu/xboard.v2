#pragma once

#include "internal/pkg/config/subscribeconf.h"

namespace xbrother {

	//调度器配置
	struct ScheduleConf {
		std::string name;					//调度器名称
		std::string conf;					//调度器配置文件

		XPACK(O(name,conf));
	};

	//策略数据库配置
	struct InfoDBConf {
		std::string name;					//数据库名称
		std::string conf;					//数据库配置文件

		XPACK(O(name,conf));
	};

	//策略服务配置，对应strategy.json
	struct StrategyConf {
		ScheduleConf schedule;
		InfoDBConf infoDB;
		int flushInfoDBInterval;			//infoDB刷新周期
		SubscribeConf subscribe;

		XPACK(O(schedule,infoDB,flushInfoDBInterval,subscribe));
	};

} // namespace xbrother
