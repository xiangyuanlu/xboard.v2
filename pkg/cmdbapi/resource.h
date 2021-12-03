#pragma once

#include <string>
#include <vector>

#include "third_party/xpack/json.h"

namespace xbrother {
	namespace resource {

		struct BoardItem {
			std::string resource_id;		//设备测点ID
			std::string name;				//设备名
			std::string board_type;			//设备类型
			std::string protocol;			//协议类型
			int is_collect;					//采集状态
			std::string limit_interval;		//命令间隔
			std::string transfer;			//IO参数

			XPACK(O(resource_id, name, board_type, protocol, is_collect, limit_interval, transfer));
			XPACK(O(resource_id, name), A(board_type, "device_type"), O(protocol, is_collect, limit_interval, transfer)); //兼容KE上CMDB返回格式
		};

		struct BoardItems {
			std::vector<BoardItem> boards;	//设备列表

			XPACK(O(boards));
			XPACK(A(boards, "devices")); //兼容KE上CMDB返回格式
		};

	} // namespace resource
} // namespace xbrother
