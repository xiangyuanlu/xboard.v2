#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//grpc服务配置
	struct GrpcConf {
		std::string ip;
		int port;

		XPACK(O(ip,port));
	};

} // namespace xbrother
