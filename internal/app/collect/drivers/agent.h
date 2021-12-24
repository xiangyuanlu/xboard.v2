#pragma once

#include <string>
#include <vector>

#include "pkg/boarddef/spot_value.h"
#include "pkg/boarddef/board_info.h"

class ISpotInfo {
	public:
		ISpotInfo() {};

		virtual ~ISpotInfo() {};

		virtual std::string GetName() = 0;

		virtual std::string GetResource() = 0;

		virtual int GetID()=0;

		virtual std::string GetValue() = 0;

		virtual uint8_t GetStatus() = 0;

		virtual float GetQuality() = 0;

		virtual int64_t GetTimestamp() = 0;

		virtual int GetCommandID() { return 0;};
};
struct SpotLogInfo {
	std::shared_ptr<ISpotInfo> spot;
	std::string value;
};
struct CommandLogInfo {
	int command_id;
	int error_code;
	std::vector<std::string> content;
	std::vector<std::shared_ptr<SpotLogInfo>> spots;
};


namespace xbrother {

	//采集代理基类
	class IAgent {
		public:
			IAgent() {};

			virtual ~IAgent() {};

			virtual bool Start() = 0;

			virtual bool Stop() = 0;

			//更新设备
			//--resourceIDs设备ID列表
			virtual int Update(
					const std::vector<std::string> &resourceIDs) = 0;

			//删除设备
			//--resourceIDs设备ID列表
			virtual int Delete(
					const std::vector<std::string> &resourceIDs) = 0;

			//对某个设备某个测点设置值
			//--board_resourceID设备ID
			//--spot_resourceID测点ID
			//--value设置值
			virtual int Control(
					const std::string &board_resourceID,
					const std::string &spot_resourceID,
					const std::string &value) = 0;

			//获取设备测点值及其状态
			//--board_resourceID设备ID
			//--read_spots读测点测点值
			//--write_spots写测点测点值
			virtual int GetSpots(
					const std::string &board_resourceID,
					std::vector<std::shared_ptr<SpotValue>> &read_spots,
					std::vector<std::shared_ptr<SpotValue>> &write_spots) = 0;

			//调试设备（发送命令）
			//--board_resourceID设备ID
			//--debug_id时间戳
			//--logs调试返回结果
			virtual int Debug(
					const std::string &board_resourceID,
					const std::string &debug_id,
					std::vector<std::shared_ptr<CommandLogInfo>> &logs) = 0;

			//测试打开端口和收发命令是否正常
			//--board_resourceID设备ID
			//--res测试结果（错误码）
			virtual int Test(
					const std::string &board_resourceID,
					std::vector<int> &res) = 0;

			//改变采集状态
			//--board_resourceIDs设备ID列表
			//--is_collect是否采集的标志
			virtual int ChangeCollectStatus(
					const std::vector<std::string> &board_resourceIDs,
					bool is_collect) = 0;

			//获取设备运行状态
			//--board_resourceIDs设备ID列表
			//--info设备运行状态列表
			virtual int GetStatus(
					const std::vector<std::string> &board_resourceIDs,
					std::vector<std::shared_ptr<BoardStatus>> &info) = 0;

			//高级操作（可扩展）
			//--board_resourceID设备ID
			//--is_extend是否扩展
			//--operate_func操作类型
			//--params操作传入参数
			//--res返回结果
			virtual int PrivateOperate(
					const std::string &board_resourceID,
					bool is_extend,
					const std::string &operate_func,
					const std::string &params,
					std::string &res) { return 0; };
	};

} // namespace xbrother

