#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//Sqlite配置
	struct SqliteConf {
		std::string path;						//db文件路径

		XPACK(O(path));
	};

} // namespace xbrother
