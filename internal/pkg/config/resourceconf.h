#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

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
		std::string child_uri;

		XPACK(O(mode,path,ip,port,retry_times,timeout,per_count,list_uri,info_uri,count_uri,child_uri));
	};

}
