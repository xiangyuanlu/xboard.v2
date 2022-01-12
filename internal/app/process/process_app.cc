#include "process_app.h"

#include "internal/appmgr/app_manager.h"

#include "pkg/util/log/log.h"

#include "pkg/error/error_code.h"

namespace xbrother {
	namespace xboard {

		ProcessApp::ProcessApp() {
			isStarted = false;
			cfg_ = nullptr;
			pluginMgr_ = new ProcessPluginManager;
			queueMgr_ = new ProcessQueueManager;
			pool_ = nullptr;
		}

		ProcessApp::~ProcessApp() {
			delete queueMgr_;
			delete pluginMgr_;
#ifndef LIBGO
			delete pool_;
#endif
		}

		bool ProcessApp::Init(IAppContext * context) {
			if (context == nullptr) {
				Error("context is null");
				return false;
			}

			//解析process服务配置文件
			cfg_ = std::make_shared<ProcessConf>();
			AppManager * appmgr = dynamic_cast<AppManager*>(context);
			if (appmgr == nullptr) {
				Error("dynamic_cast failed");
				return false;
			}
			xpack::json::decode_file(appmgr->GetXboardConf()->process.conf, *cfg_);

			//初始化处理器插件管理器
			if (!pluginMgr_->Init(cfg_->processor_manager.processors,
						cfg_->processor_manager.plugin_path)) {
				Errorf("plugin manager init failed");
				return false;
			}
			Infof("plugin init");

			//初始化处理器队列管理器
			if (!queueMgr_->Init(cfg_->queues)) {
				Errorf("queue manager init failed");
				return false;
			}
			Infof("queue init");

			//基于队列配置构建队列名与处理器名映射、用到的处理器集合
			for (auto & conf : cfg_->queues) {
				queueToProcessorNames_[conf.name] = std::vector<std::string>();
				for (auto & processor : conf.processors) {
					queueToProcessorNames_[conf.name].push_back(processor);
					processor_used_[processor] = true;
				}
			}

			return true;
		}

		bool ProcessApp::Start() {
			if (!isStarted) {
				//创建并初始化所有的处理器
				if (!createProcessors()) {
					Error("createProcessors failed");
					return false;
				}

#ifdef LIBGO
				//创建并启动协程池，设置最大协程数
				pool_ = co::AsyncCoroutinePool::Create();
				if (pool_ == nullptr) {
					Error("co::AsyncCoroutinePool::Create failed");
					return false;
				}
				pool_->InitCoroutinePool(cfg_->threadPool.maxCoroutineCount);
				pool_->Start(cfg_->threadPool.minThreadNumber, cfg_->threadPool.maxThreadNumber);
#else
				//创建并启动线程池，设置最大线程数
				pool_ = new ThreadPool(cfg_->threadPool.maxThreadNumber);
				if (pool_ == nullptr) {
					Error("new ThreadPool failed");
					return false;
				}
#endif

				Info("ProcessApp started");
				isStarted = true;
			}

			return true;
		}

		bool ProcessApp::Stop() {
			bool flag = true;
			if (isStarted) {
				//释放掉所有的处理器
				if (!destroyProcessors()) {
					Error("destroyProcessors failed");
					flag = false;
				}

				Infof("ProcessApp stopped");
				isStarted = false;
			}

			return flag;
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

		bool ProcessApp::createProcessors() {
			int ret = 0;
			auto processorsConf = pluginMgr_->GetProcessorsConf();
			for (auto & conf : processorsConf->processors) {
				//用不到的处理器无需创建
				if (processor_used_.find(conf.name) == processor_used_.end()) continue;

				//创建处理器
				std::shared_ptr<Processor> processor;
				if (!pluginMgr_->CreateProcessor(conf.name, processor)) {
					Error("CreateProcessor processorName:{} failed", conf.name);
					return false;
				}
				Info("CreateProcessor processorName:{}", conf.name);

				//初始化处理器
				ret = processor->InitProcessor();
				if (ret != SUCCESS_X) {
					Error("InitProcessor processorName:{} failed:{}", conf.name, getErrMsg(ret));
					return false;
				}
				Info("InitProcessor processorName:{}", conf.name);

				//更新处理器名与处理器映射
				nameToProcessorLock_.lock();
				nameToProcessor_[conf.name] = processor;
				nameToProcessorLock_.unlock();
			}

			return true;
		}

		bool ProcessApp::destroyProcessors() {
			bool flag = true;
			int ret = 0;
#ifdef LIBGO
			std::lock_guard<co_mutex> lock(nameToProcessorLock_);
#else
			std::lock_guard<std::mutex> lock(nameToProcessorLock_);
#endif
			for (auto & np : nameToProcessor_) {
				ret = np.second->FreeProcessor(); //释放掉处理器
				if (ret != SUCCESS_X) {
					flag = false;
					Error("FreeProcessor processorName:{} failed:{}", np.first, getErrMsg(ret));
				} else {
					Info("FreeProcessor processorName:{}", np.first);
				}
			}

			return flag;
		}

	} //namespace xboard
} //namespace xbrother
