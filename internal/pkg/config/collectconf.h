#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//产品及版本配置
	struct CommonConf {
		std::string version;
		std::string product;

		XPACK(O(version,product));
	};

	//CMDB配置
	struct ResourceConf {
		std::string mode;
		std::string path;
		std::string ip;
		int port;
		int retry_times;
		int timeout;
		int per_count;
		std::string list_uri;
		std::string info_uri;
		std::string count_uri;

		XPACK(O(mode,path,ip,port,retry_times,timeout,per_count,list_uri,info_uri,count_uri));
	};

	//失败队列配置
	struct FailQueueConf {
		int capacity;
		int sleepInterval;

		XPACK(O(capacity,sleepInterval));
	};

	//协程配置
	struct CoroutineConf {
		int minThreadNumber;			//最小系统线程数
		int maxThreadNumber;			//最大系统线程数

		XPACK(O(minThreadNumber,maxThreadNumber));
	};

	//AgentManger配置
	struct AgentMgrConf {
		std::string agents;				//采集代理基础配置（名称、协议、插件文件等）
		std::string template_path;		//点表目录
		std::string protocol_path;		//协议目录
		std::string plugin_path;		//插件目录
		std::string virtual_path;		//虚拟设备目录
		FailQueueConf failQueue;		//失败队列配置
		CoroutineConf coroutine;		//协程配置（线程数）

		XPACK(O(agents,template_path,protocol_path,plugin_path,virtual_path,failQueue,coroutine));
	};

	//回调形式数据中转站配置
	struct LocalConf {
		int capacity;					//channel队列长度

		XPACK(O(capacity));
	};

	//rpc形式数据中转站配置
	struct RemoteConf {
		std::string ip;					//rpc服务器IP
		int port;						//rpc服务器端口
		int maxConnection;				//rpc连接池最大连接数
		int maxIdleConnection;			//rpc连接池最大空闲连接数
		int reserveConnection;			//rpc连接池预创建连接数
		int getConnectionTimeout;		//获取连接超时（毫秒）
		bool checkAliveOnGet;			//获取连接检查连接有效性
		bool checkAliveOnPut;			//归还连接检查连接有效性

		XPACK(O(ip,port,maxConnection,maxIdleConnection,reserveConnection,getConnectionTimeout,checkAliveOnGet,checkAliveOnPut));
	};

	//数据中转站配置
	struct DataTransitConf {
		LocalConf local;
		RemoteConf remote;

		XPACK(O(local,remote));
	};

	//下游处理器队列配置
	struct ProcessQueueConf {
		std::string pushValueQueue;		//推送测点的队列名
		std::string pushEventQueue;		//推送事件的队列名

		XPACK(O(pushValueQueue,pushEventQueue));
	};

	//采集服务配置，对应collect.json
	struct CollectConf {
		CommonConf common;
		ResourceConf resource;
		AgentMgrConf agent_manager;
		DataTransitConf datatransit;
		ProcessQueueConf processQueue;

		XPACK(O(common,resource,agent_manager,datatransit,processQueue));
	};

} // namespace xbrother
