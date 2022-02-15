#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//一条队列配置
	struct QueueConf {
		std::string topic;						//订阅的topic
		std::string queue;						//订阅队列名
		std::string type;						//队列类型
		int capacity;							//队列容量
		std::vector<std::string> processors;	//处理器列表

		XPACK(O(topic,queue,type,capacity,processors));
	};

} // namespace xbrother
