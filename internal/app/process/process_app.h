#pragma once

#include "process_impl.h"
#include "process_plugin_manager.h"
#include "process_queue_manager.h"

#include "internal/app/app.h"
#include "internal/appmgr/appmgr.h"
#include "internal/pkg/config/processconf.h"
#include "internal/pkg/broker/broker.h"

#include "third_party/libgo/libgo/coroutine.h"

namespace xbrother {
	namespace xboard {

		class ProcessApp: public IApp, public IBroker {
			public:
				ProcessApp();

				~ProcessApp() override;

				bool Init(IAppContext * context) override;

				bool Start() override;

				bool Stop() override;

				std::string GetName() override;

				std::string GetVersion() override;

				int Subscribe(const std::string &queueName, std::shared_ptr<IQueue> &queue) override;

				int Publish(const std::string &queueName, std::string &data) override;

			private:
				//遍历每个处理器配置，创建并初始化处理器
				bool createProcessors();

				//释放掉所有的处理器
				bool destroyProcessors();

			private:
				bool isStarted;																		//process启动标志
				std::shared_ptr<ProcessConf> cfg_;													//process配置
				std::unordered_map<std::string, std::vector<std::string>> queueToProcessorNames_;	//队列名与处理器名映射
				std::unordered_map<std::string, bool> processor_used_;								//队列中用到的处理器集合
				ProcessPluginManager * pluginMgr_;													//处理器插件管理器
				processQueueManager * queueMgr_;													//处理器队列管理器
				std::unordered_map<std::string, std::shared_ptr<Processor>> nameToProcessor_;   	//处理器名与处理器映射
				co_mutex nameToProcessorLock_;														//映射互斥锁
				co::AsyncCoroutinePool * coroutinePool_;											//协程池
		};

	} //xboard
} //xbrother

