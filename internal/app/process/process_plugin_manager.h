#pragma once

#include "internal/app/process/process_plugin.h"

#include "internal/pkg/config/processorsconf.h"

#ifdef LIBGO
#include "third_party/libgo/libgo/coroutine.h"
#else
#include <mutex>
#endif

namespace xbrother {
	namespace xboard {

		class ProcessPluginManager {
			public:
				ProcessPluginManager();

				~ProcessPluginManager();

				//初始化处理器插件管理器
				//--processorsConfFile处理器基础配置（名称、插件文件等）
				//--pluginPath处理器插件目录
				int Init(const std::string &processorsConfFile, const std::string &pluginPath);

				//根据处理器名创建处理器
				//--processorName处理器名称
				//--processor返回的处理器
				int CreateProcessor(const std::string &processorName, std::shared_ptr<Processor> &processor);

				//根据处理器名找到对应的处理器配置
				//--processorName处理器名称
				ProcessorConf * GetProcessorConf(const std::string &processorName);

				//返回所有的处理器配置
				std::shared_ptr<ProcessorsConf> GetProcessorsConf();

			private:
				std::shared_ptr<ProcessorsConf> cfg_;												//处理器配置
				std::unordered_map<std::string, int> processToProcessorConfIndex;					//处理器名与处理器配置索引映射
				std::string plugin_path_;															//插件路径
				std::unordered_map<std::string, std::shared_ptr<IProcessPlugin>> processToPlugin_;	//处理器名与插件映射
#ifdef LIBGO
				co_mutex processToPluginLock_;														//上面映射互斥锁
#else
				std::mutex processToPluginLock_;														//上面映射互斥锁
#endif

				//根据处理器名初始化并加载处理器插件
				int initPlugin(const std::string &processorName, std::shared_ptr<IProcessPlugin> &plugin);
		};

	} // namespace xboard
} // namespace xbrother
