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

				//删除队列
				void DeleteQueue(const std::shared_ptr<IQueue> &queue);

				//根据topic和队列名定位到相应的队列实体
				void FindQueueByName(const std::string &topicName, const std::string &queueName, std::shared_ptr<IQueue> &queue);

				//根据topic名定位所有的队列实体
				void FindQueuesByTopic(const std::string &topicName, std::vector<std::shared_ptr<IQueue>> &queues);

				//根据队列实体定位topic
				std::string GetQueueTopic(const std::shared_ptr<IQueue> &queue);

				//根据队列实体定位队列名
				std::string GetQueueName(const std::shared_ptr<IQueue> &queue);

				//判断队列是否存在
				bool IsQueueExist(const std::shared_ptr<IQueue> &queue);

			private:
				//设置topic、队列名、队列实体三元映射
				void setQueueByName(const std::string &topicName, const std::string &queueName, const std::shared_ptr<IQueue> &queue);

				//设置队列实体与topic映射
				void setTopicByQueue(const std::shared_ptr<IQueue> &queue, const std::string &topicName);

				//设置队列实体与队列名映射
				void setNameByQueue(const std::shared_ptr<IQueue> &queue, const std::string &queueName);

				//删除topic、队列名、队列实体三元映射
				void delNameToQueue(const std::string &topicName, const std::string &queueName);

				//删除队列实体与topic映射
				void delQueueToTopic(const std::shared_ptr<IQueue> &queue);

				//删除队列实体与队列名映射
				void delQueueToName(const std::shared_ptr<IQueue> &queue);

			private:
				std::unordered_map<std::string,
					std::unordered_map<std::string,
					std::shared_ptr<IQueue>>> nameToQueues_;				//topic、队列名、队列实体三元映射
				std::unordered_map<std::shared_ptr<IQueue>,
					std::string> queueToName_;								//队列实体与队列名映射
				std::unordered_map<std::shared_ptr<IQueue>,
					std::string> queueToTopic_;								//队列实体与topic名映射
#ifdef LIBGO
				co_mutex nameToQueuesLock_,
						 queueToNameLock_,
						 queueToTopicLock_;									//映射互斥锁
#else
				std::shared_mutex nameToQueuesLock_,
					queueToNameLock_,
					queueToTopicLock_;										//映射互斥锁
#endif
		};

	} // namespace xboard
} // namespace xbrother

