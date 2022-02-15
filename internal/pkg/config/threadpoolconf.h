#pragma once

#include "third_party/xpack/json.h"

namespace xbrother {

	//线程池配置
	struct ThreadPoolConf {
		int maxCoroutineCount;					//最大协程数
		int minThreadNumber;					//最小系统线程数
		int maxThreadNumber;					//最大系统线程数

		XPACK(O(maxCoroutineCount,minThreadNumber,maxThreadNumber));
	};

} // namespace xbrother
