#pragma once

#include <unordered_map>

#include "internal/pkg/queue/queue.h"
#include "internal/pkg/config/queueconf.h"
#include "internal/pkg/config/processconf.h"

#ifdef LIBGO
#include "third_party/libgo/libgo/coroutine.h"
#else
#include <shared_mutex>
#endif

namespace xbrother {
	namespace xboard {

		class ProcessQueueManager {
			public:
				ProcessQueueManager();

				~ProcessQueueManager();

				//初始化配置
				int Init();

				//创建队列，传入队列配置
				int CreateQueue(const QueueConf *conf, std::shared_ptr<IQueue> &queue);

				//根据topic和队列名定位到相应的队列实体
				void FindQueueByName(const std::string &topicName, const std::string &queueName, std::shared_ptr<IQueue> &queue);

				//根据topic名定位所有的队列实体
				void FindQueuesByTopic(const std::string &topicName, std::vector<std::shared_ptr<IQueue>> &queues);

				//根据队列实体定位队列名
				std::string GetQueueName(const std::shared_ptr<IQueue> &queue);

			private:
				//设置topic、队列名、队列实体三元映射
				void setQueueByName(const std::string &topicName, const std::string &queueName, const std::shared_ptr<IQueue> &queue);

				//设置队列实体与队列名映射
				void setNameByQueue(const std::shared_ptr<IQueue> &queue, const std::string &queueName);

			private:
				std::unordered_map<std::string,
					std::unordered_map<std::string,
					std::shared_ptr<IQueue>>> nameToQueues_;				//topic、队列名、队列实体三元映射
				std::unordered_map<std::shared_ptr<IQueue>,
					std::string> queueToName_;								//队列实体与队列名映射
#ifdef LIBGO
				co_mutex nameToQueuesLock_, queueToNameLock_;				//映射互斥锁
#else
				std::shared_mutex nameToQueuesLock_, queueToNameLock_;		//映射互斥锁
#endif
		};

	} // namespace xboard
} // namespace xbrother

