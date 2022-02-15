#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

	//MDBX存储配置
	struct MDBXConf {
		std::string path;						//db目录

		XPACK(O(path));
	};

} // namespace xbrother
