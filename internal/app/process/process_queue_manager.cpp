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

		int ProcessQueueManager::Init() {
			return SUCCESS_X;
		}

		int ProcessQueueManager::CreateQueue(const QueueConf *conf, std::shared_ptr<IQueue> &queue) {
			//根据队列配置初始化队列
			if (conf->type == "chan") {//ProcessQueueByChan类型队列
				queue = std::make_shared<ProcessQueueByChan>(conf->capacity);
				if (queue == nullptr) {
					Error("init ProcessQueueByChan failed:{}", getErrMsg(MEMORY_FULL_ERROR));
					return MEMORY_FULL_ERROR;
				}
			} else {
				Error("queue type:{} is not supported", conf->type);
				return PARAMS_ERROR;
			}

			//管理topic名、队列名与队列实体映射关系
			setQueueByName(conf->topic, conf->queue, queue);
			setTopicByQueue(queue, conf->topic);
			setNameByQueue(queue, conf->queue);
			return SUCCESS_X;
		}

		void ProcessQueueManager::DeleteQueue(const std::shared_ptr<IQueue> &queue) {
			//获取topic和队列名
			std::string topicName = GetQueueTopic(queue);
			std::string queueName = GetQueueName(queue);

			//清理映射
			delNameToQueue(topicName, queueName);
			delQueueToTopic(queue);
			delQueueToName(queue);
		}

		void ProcessQueueManager::FindQueueByName(const std::string &topicName, const std::string &queueName, std::shared_ptr<IQueue> &queue) {
			queue = nullptr;
			nameToQueuesLock_.lock_shared();
			auto it = nameToQueues_.find(topicName);
			if (it != nameToQueues_.end()) {
				auto it2 = it->second.find(queueName);
				if (it2 != it->second.end()) {
					queue = it2->second;
				}
			}
			nameToQueuesLock_.unlock_shared();
		}

		void ProcessQueueManager::FindQueuesByTopic(const std::string &topicName, std::vector<std::shared_ptr<IQueue>> &queues) {
			queues.clear();

			nameToQueuesLock_.lock_shared();
			auto it = nameToQueues_.find(topicName);
			if (it != nameToQueues_.end()) {
				queues.reserve(it->second.size());
				for (auto & it2 : it->second) {
					queues.emplace_back(it2.second);
				}
			}
			nameToQueuesLock_.unlock_shared();
		}

		std::string ProcessQueueManager::GetQueueTopic(const std::shared_ptr<IQueue> &queue) {
			queueToTopicLock_.lock_shared();
			std::string topicName = queueToTopic_[queue];
			queueToTopicLock_.unlock_shared();
			return topicName;
		}

		std::string ProcessQueueManager::GetQueueName(const std::shared_ptr<IQueue> &queue) {
			queueToNameLock_.lock_shared();
			std::string queueName = queueToName_[queue];
			queueToNameLock_.unlock_shared();
			return queueName;
		}

		bool ProcessQueueManager::IsQueueExist(const std::shared_ptr<IQueue> &queue) {
			queueToTopicLock_.lock_shared();
			bool exist = queueToTopic_.find(queue) != queueToTopic_.end();
			queueToTopicLock_.unlock_shared();
			return exist;
		}

		void ProcessQueueManager::setQueueByName(const std::string &topicName, const std::string &queueName, const std::shared_ptr<IQueue> &queue) {
			nameToQueuesLock_.lock();
			auto it = nameToQueues_.find(topicName);
			if (it == nameToQueues_.end()) {
				nameToQueues_[topicName] = std::unordered_map<std::string, std::shared_ptr<IQueue>>();
				it = nameToQueues_.find(topicName);
			}
			it->second[queueName] = queue;
			nameToQueuesLock_.unlock();
		}

		void ProcessQueueManager::setTopicByQueue(const std::shared_ptr<IQueue> &queue, const std::string &topicName) {
			queueToTopicLock_.lock();
			queueToTopic_[queue] = topicName;
			queueToTopicLock_.unlock();
		}

		void ProcessQueueManager::setNameByQueue(const std::shared_ptr<IQueue> &queue, const std::string &queueName) {
			queueToNameLock_.lock();
			queueToName_[queue] = queueName;
			queueToNameLock_.unlock();
		}

		void ProcessQueueManager::delNameToQueue(const std::string &topicName, const std::string &queueName) {
			nameToQueuesLock_.lock();
			auto it = nameToQueues_.find(topicName);
			if (it != nameToQueues_.end()) {
				it->second.erase(queueName);
			}
			nameToQueuesLock_.unlock();
		}

		void ProcessQueueManager::delQueueToTopic(const std::shared_ptr<IQueue> &queue) {
			queueToTopicLock_.lock();
			queueToTopic_.erase(queue);
			queueToTopicLock_.unlock();
		}

		void ProcessQueueManager::delQueueToName(const std::shared_ptr<IQueue> &queue) {
			queueToNameLock_.lock();
			queueToName_.erase(queue);
			queueToNameLock_.unlock();
		}

	} // namespace xboard
} // namespace xbrother

