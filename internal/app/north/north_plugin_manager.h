#pragma once

#include <mutex>
#include <unordered_map>

#include "internal/app/north/north_plugin.h"
#include "internal/pkg/config/northsconf.h"

namespace xbrother {
	namespace xboard {

		class NorthPluginManager {
			public:
				NorthPluginManager();

				~NorthPluginManager();

				//初始化北向插件管理器
				//--northsConfFile北向代理基础配置（名称、协议、插件文件等）
				//--protocolPath和pluginPath分别是协议和插件目录
				int Init(const std::string &northsConfFile, const std::string &protocolPath, const std::string &pluginPath);

				//根据北向代理名创建北向代理
				//--northName北向代理名称
				//--northor返回的北向代理
				int CreateNorth(const std::string &northName, std::shared_ptr<Northor> &northor);

				//根据协议找到北向代理名
				//--protocolName协议名称
				//--northName北向代理名称
				int GetNorthName(const std::string &protocolName, std::string &northName);

				//根据北向代理名找到对应的北向代理配置
				//--northName北向代理名称
				NorthorConf * GetNorthorConfByNorthName(const std::string &northName);

				//根据协议找到对应的北向代理配置
				//--protocolName北向代理协议
				NorthorConf * GetNorthorConfByProtocolName(const std::string &protocolName);

			private:
				std::shared_ptr<NorthorsConf> cfg_;												//norths配置
				std::unordered_map<std::string, int> northToNorthsConfIndex;					//北向代理名与NorthsConf索引映射
				std::string protocol_path_;														//协议路径
				std::string plugin_path_;														//插件路径
				std::unordered_map<std::string, std::string> protoToNorth_;						//协议与北向代理名映射
				std::unordered_map<std::string, std::shared_ptr<INorthPlugin>> northToPlugin_;	//北向代理名与插件映射
				std::mutex protoToNorthLock_, northToPluginLock_;								//上面两个映射互斥锁

				//根据北向代理名初始化并加载北向代理插件
				int initPlugin(const std::string &northName, std::shared_ptr<INorthPlugin> &plugin);
		};

	} // namespace xboard
} // namespace xbrother
