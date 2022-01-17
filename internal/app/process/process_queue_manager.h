#pragma once

#include <unordered_map>

#include "internal/pkg/queue/queue.h"
#include "internal/pkg/config/processconf.h"

#ifdef LIBGO
#include "third_party/libgo/libgo/coroutine.h"
#else
#include <mutex>
#endif

namespace xbrother {
	namespace xboard {

		class ProcessQueueManager {
			public:
				ProcessQueueManager();

				~ProcessQueueManager();

				//初始化配置及队列映射关系，不做队列实体初始化
				//--processQueuesConf队列基础配置（名称、容量、处理器等）
				int Init(std::vector<QueueConf> &processQueuesConf);

				//创建队列
				//--queueName队列名
				//--queue返回的队列
				int CreateQueue(const std::string &queueName, std::shared_ptr<IQueue> &queue);

				//往队列中追加数据
				//--queueName队列名
				//--data追加的数据
				int Push(const std::string &queueName, std::string &data);

			private:
				std::unordered_map<std::string, QueueConf*> nameToQueueConf;							//队列名与队列配置映射
				std::unordered_map<std::string, std::vector<std::shared_ptr<IQueue>>> nameToQueues_;	//队列名与队列映射
#ifdef LIBGO
				co_mutex nameToQueuesLock_;																//映射互斥锁
#else
				std::mutex nameToQueuesLock_;																//映射互斥锁
#endif
		};

	} // namespace xboard
} // namespace xbrother

