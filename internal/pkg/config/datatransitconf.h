#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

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

} // namespace xbrother
