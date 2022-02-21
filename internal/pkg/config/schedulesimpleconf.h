#pragma once

#include "internal/pkg/config/threadpoolconf.h"

namespace xbrother {

	//数据触发策略配置
	struct DataTriggerConf {
		bool enable;							//开启标志

		XPACK(O(enable));
	};

	//事件触发策略配置
	struct EventTriggerConf {
		bool enable;							//开启标志

		XPACK(O(enable));
	};

	//时间触发策略配置
	struct TimeTriggerConf {
		bool enable;							//开启标志
		int cycle;								//时间触发周期

		XPACK(O(enable,cycle));
	};

	//触发策略配置
	struct TriggerPolicyConf {
		DataTriggerConf dataTrigger;			//数据触发策略
		EventTriggerConf eventTrigger;			//事件触发策略
		TimeTriggerConf timeTrigger;			//时间触发策略

		XPACK(O(dataTrigger,eventTrigger,timeTrigger));
	};

	//解释器配置
	struct InterpreteConf {
		std::string name;						//解释器名称
		std::string conf;						//解释器配置文件

		XPACK(O(name,conf));
	};

	//简单策略调度器配置
	struct SimpleScheduleConf {
		ThreadPoolConf threadPool;				//线程池
		TriggerPolicyConf triggerPolicy;		//触发策略
		InterpreteConf interprete;				//解释器

		XPACK(O(threadPool,triggerPolicy,interprete));
	};

} // namespace xbrother
