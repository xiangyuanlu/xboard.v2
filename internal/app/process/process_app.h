#pragma once

#include <atomic>

#include "internal/app/process/process_impl.h"
#include "internal/app/process/process_plugin_manager.h"
#include "internal/app/process/process_queue_manager.h"

#include "internal/app/app.h"

#ifdef LIBGO
#include "third_party/libgo/libgo/coroutine.h"
#else
#include "third_party/ThreadPool/ThreadPool.h"
#endif

namespace xbrother {
	namespace xboard {

		class ProcessApp: public IApp, public IBroker {
			public:
				ProcessApp();

				~ProcessApp() override;

				static ProcessApp * GetInstance();

				int Init(IAppContext * context) override;

				int Start() override;

				int Stop() override;

				std::string GetName() override;

				std::string GetVersion() override;

				int Subscribe(const std::string &queueName, std::shared_ptr<IQueue> &queue) override;

				int Publish(const std::string &queueName, std::string &data) override;

			private:
				//遍历每个处理器配置，创建并初始化处理器
				int createProcessors();

				//释放掉所有的处理器
				int destroyProcessors();

			private:
				static ProcessApp * g_pProcessApp;													//处理服务单例
				std::atomic<bool> isStarted;														//process启动标志
				std::shared_ptr<ProcessConf> cfg_;													//process配置
				std::unordered_map<std::string, std::vector<std::string>> queueToProcessorNames_;	//队列名与处理器名映射
				std::unordered_map<std::string, bool> processor_used_;								//队列中用到的处理器集合
				std::shared_ptr<ProcessPluginManager> pluginMgr_;									//处理器插件管理器
				std::shared_ptr<ProcessQueueManager> queueMgr_;										//处理器队列管理器
				std::unordered_map<std::string, std::shared_ptr<Processor>> nameToProcessor_;   	//处理器名与处理器映射
#ifdef LIBGO
				co_mutex nameToProcessorLock_;														//映射互斥锁
				co::AsyncCoroutinePool * pool_;														//协程池
#else
				std::mutex nameToProcessorLock_;													//映射互斥锁
				ThreadPool * pool_;																	//线程池
#endif
		};

#ifdef __cplusplus
		extern "C" {
#endif
			IApp * CreateApp();
#ifdef __cplusplus
		}
#endif

	} // namespace xboard
} // namespace xbrother

