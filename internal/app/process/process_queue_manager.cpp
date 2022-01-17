#include "internal/app/process/process_queue_manager.h"
#include "internal/app/process/process_queue_chan.h"

#include "pkg/util/log/log.h"
#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		ProcessQueueManager::ProcessQueueManager() {
		}

		ProcessQueueManager::~ProcessQueueManager() {
		}

		int ProcessQueueManager::Init(std::vector<QueueConf> &processQueuesConf) {
			for (auto & conf : processQueuesConf) {
				nameToQueueConf[conf.name] = &conf;
				nameToQueues_[conf.name] = std::vector<std::shared_ptr<IQueue>>();
			}

			return SUCCESS_X;
		}

		int ProcessQueueManager::CreateQueue(const std::string &queueName, std::shared_ptr<IQueue> &queue) {
			//查找队列配置
			auto it = nameToQueueConf.find(queueName);
			if (it == nameToQueueConf.end()) {
				Error("cannot find QueueConf by name:{}", queueName);
				return NOT_EXIST_ERROR;
			}

			//根据队列配置初始化队列
			if (it->second->type == "chan") {//ProcessQueueByChan类型队列
				queue = std::make_shared<ProcessQueueByChan>(it->second->capacity);
				if (queue == nullptr) {
					Error("init ProcessQueueByChan failed:{}", getErrMsg(MEMORY_FULL_ERROR));
					return MEMORY_FULL_ERROR;
				}
			} else {
				Error("queue type:{} is not supported", it->second->type);
				return PARAMS_ERROR;
			}

			//更新队列名与队列映射关系
			nameToQueuesLock_.lock();
			nameToQueues_[queueName].push_back(queue);
			nameToQueuesLock_.unlock();
			return SUCCESS_X;
		}

		int ProcessQueueManager::Push(const std::string &queueName, std::string &data) {
			//根据队列名找到队列
#ifdef LIBGO
			std::lock_guard<co_mutex> lock(nameToQueuesLock_);
#else
			std::lock_guard<std::mutex> lock(nameToQueuesLock_);
#endif
			auto it = nameToQueues_.find(queueName);
			if (it == nameToQueues_.end()) {
				Error("cannot find queue by name:{}", queueName);
				return NOT_EXIST_ERROR;
			}

			//将数据追加到队列
			for (auto & queue : it->second) {
				if (!queue->Push(data)) {
					Error("push data to queue:{} failed:{}", queueName, getErrMsg(QUEUE_FULL_ERROR));
					return QUEUE_FULL_ERROR;
				}
			}

			return SUCCESS_X;
		}

	} // namespace xboard
} // namespace xbrother

