#pragma once

#include "internal/pkg/config/queueconf.h"

namespace xbrother {

	//订阅的所有队列配置
	struct SubscribeConf {
		QueueConf valueQueue;					//测点值队列配置
		QueueConf eventQueue;					//事件队列配置
		int sleepInterval;						//睡眠间隔

		XPACK(O(valueQueue,eventQueue,sleepInterval));
	};

} // namespace xbrother
