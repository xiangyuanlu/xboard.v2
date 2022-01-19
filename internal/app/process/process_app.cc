#include "internal/app/process/process_app.h"

#include "internal/appmgr/app_manager.h"

#include "pkg/util/log/log.h"

#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		ProcessApp * ProcessApp::g_pProcessApp = new ProcessApp;

		ProcessApp::ProcessApp() : isStarted(false), pool_(nullptr) {
		}

		ProcessApp::~ProcessApp() {
#ifndef LIBGO
			if (pool_) delete pool_;
#endif
		}

		ProcessApp * ProcessApp::GetInstance() {
			return g_pProcessApp;
		}

		int ProcessApp::Init(IAppContext * context) {
			int ret = 0;
			if (context == nullptr) {
				Error("context is null");
				return PARAMS_ERROR;
			}

			//解析process服务配置文件
			cfg_ = std::make_shared<ProcessConf>();
			AppManager * appmgr = dynamic_cast<AppManager*>(context);
			if (appmgr == nullptr) {
				Error("dynamic_cast AppManager failed");
				return PARAMS_ERROR;
			}
			AppConf * appConf = appmgr->GetAppConfByName("process");
			if (appConf == nullptr) {
				Error("GetAppConfByName process return null");
				return PARAMS_ERROR;
			}
			xpack::json::decode_file(appConf->conf, *cfg_);

			//初始化处理器插件管理器
			pluginMgr_ = std::make_shared<ProcessPluginManager>();
			if (!pluginMgr_ || SUCCESS_X != (ret = pluginMgr_->Init(
							cfg_->processor_manager.processors,
							cfg_->processor_manager.plugin_path))) {
				Error("process plugin manager init failed:{}", getErrMsg(ret));
				return PLUGIN_INIT_ERROR;
			}
			Info("process plugin manager init success");

			//初始化处理器队列管理器
			queueMgr_ = std::make_shared<ProcessQueueManager>();
			if (!queueMgr_ || SUCCESS_X != (ret = queueMgr_->Init(cfg_->queues))) {
				Error("process queue manager init failed:{}", getErrMsg(ret));
				return QUEUE_INIT_ERROR;
			}
			Info("process queue manager init success");

			//基于队列配置构建队列名与处理器名映射、用到的处理器集合
			for (auto & conf : cfg_->queues) {
				queueToProcessorNames_[conf.name] = std::vector<std::string>();
				for (auto & processor : conf.processors) {
					queueToProcessorNames_[conf.name].push_back(processor);
					processor_used_[processor] = true;
				}
			}

			return SUCCESS_X;
		}

		int ProcessApp::Start() {
			int ret = 0;
			if (!isStarted) {
				//创建并初始化所有的处理器
				ret = createProcessors();
				if (ret != SUCCESS_X) {
					Error("createProcessors failed");
					return ret;
				}

#ifdef LIBGO
				//创建并启动协程池，设置最大协程数
				pool_ = co::AsyncCoroutinePool::Create();
				if (pool_ == nullptr) {
					Error("co::AsyncCoroutinePool::Create failed");
					return THREAD_CREATE_ERROR;
				}
				pool_->InitCoroutinePool(cfg_->threadPool.maxCoroutineCount);
				pool_->Start(cfg_->threadPool.minThreadNumber, cfg_->threadPool.maxThreadNumber);
#else
				//创建并启动线程池，设置最大线程数
				pool_ = new ThreadPool(cfg_->threadPool.maxThreadNumber);
				if (pool_ == nullptr) {
					Error("new ThreadPool failed");
					return THREAD_CREATE_ERROR;
				}
#endif

				Info("process app started success");
				isStarted = true;
			}

			return SUCCESS_X;
		}

		int ProcessApp::Stop() {
			if (isStarted) {
				//释放掉所有的处理器
				int ret = destroyProcessors();
				if (ret != SUCCESS_X) {
					Error("destroyProcessors failed");
					return ret;
				}

				Info("process app stopped success");
				isStarted = false;
			}

			return SUCCESS_X;
		}

		std::string ProcessApp::GetName() {
			return "process";
		}

		std::string ProcessApp::GetVersion() {
			return "0.0.1";
		}

		int ProcessApp::Subscribe(const std::string &queueName, std::shared_ptr<IQueue> &queue) {
			//创建并返回队列给订阅者
			return queueMgr_->CreateQueue(queueName, queue);
		}

		int ProcessApp::Publish(const std::string &queueName, std::string &data) {
			//根据队列名查找对应的处理器名
			auto it = queueToProcessorNames_.find(queueName);
			if (it == queueToProcessorNames_.end()) {
				//如果队列未配置处理器，则直接写入队列
				return queueMgr_->Push(queueName, data);
			}

			//如果队列配置处理器，则将数据分别应用于各个处理器
			auto processTask = [&] {
				int ret = 0;
				std::shared_ptr<Processor> processor;
				for (auto & processorName : it->second) {
					nameToProcessorLock_.lock();
					processor = nameToProcessor_[processorName];
					nameToProcessorLock_.unlock();
					if (processor == nullptr) continue;

					//data在处理器可修改，最终输出所有处理器处理后的结果
					//Process根据需要产生新数据，通过this转发到下游处理
					ret = processor->Process(data, this);
					if (ret != SUCCESS_X) {
						Error("queue:{} processor:{} Process data:{} failed:{}",
								queueName, processorName, data, getErrMsg(ret));
						return ret;
					}
				}
				return ret;
			};

			//投递任务并等待任务完成
			int ret = 0;
#ifdef LIBGO
			co_chan<int> ch(1);
			pool_->Post<int>(ch, processTask);
			ch >> ret;
#else
			auto result = pool_->enqueue(processTask);
			ret = result.get();
#endif

			//任务执行失败，返回错误码
			if (ret != SUCCESS_X) {
				return ret;
			}

			//任务执行成功，将数据写入队列
			return queueMgr_->Push(queueName, data);
		}

		int ProcessApp::createProcessors() {
			int ret = 0;
			auto processorsConf = pluginMgr_->GetProcessorsConf();
			for (auto & conf : processorsConf->processors) {
				//用不到的处理器无需创建
				if (processor_used_.find(conf.name) == processor_used_.end()) continue;

				//创建处理器
				std::shared_ptr<Processor> processor = std::make_shared<Processor>();
				ret = pluginMgr_->CreateProcessor(conf.name, processor);
				if (ret != SUCCESS_X || !processor) {
					Error("CreateProcessor processorName:{} failed:{}", conf.name, getErrMsg(ret));
					return ret;
				}
				Info("CreateProcessor processorName:{} success", conf.name);

				//初始化处理器
				ret = processor->InitProcessor();
				if (ret != SUCCESS_X) {
					Error("InitProcessor processorName:{} failed:{}", conf.name, getErrMsg(ret));
					return ret;
				}
				Info("InitProcessor processorName:{} success", conf.name);

				//管理处理器
				nameToProcessorLock_.lock();
				nameToProcessor_[conf.name] = processor;
				nameToProcessorLock_.unlock();
			}

			return SUCCESS_X;
		}

		int ProcessApp::destroyProcessors() {
			int ret1 = 0;
			int ret2 = 0;
#ifdef LIBGO
			std::lock_guard<co_mutex> lock(nameToProcessorLock_);
#else
			std::lock_guard<std::mutex> lock(nameToProcessorLock_);
#endif
			for (auto & np : nameToProcessor_) {
				ret2 = np.second->FreeProcessor(); //释放掉处理器
				if (ret2 != SUCCESS_X) {
					ret1 = ret2;
					Error("FreeProcessor processorName:{} failed:{}", np.first, getErrMsg(ret2));
				} else {
					Info("FreeProcessor processorName:{} success", np.first);
				}
			}

			return ret1;
		}

		IApp * CreateApp() {
			return ProcessApp::GetInstance();
		}

	} //namespace xboard
} //namespace xbrother
