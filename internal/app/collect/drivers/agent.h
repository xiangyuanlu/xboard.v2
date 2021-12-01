#pragma once

#include <string>

namespace xbrother
{
	class IAgent
	{
	public:
		IAgent(){};

		virtual ~IAgent(){};

		virtual bool Start() = 0;

		virtual bool Stop() = 0;

		virtual void UpdateBoard(const std::string &resourceID) = 0;

		virtual void DeleteBoard(const std::string &resourceID) = 0;

		virtual int Control(Spot &) = 0; // 设置测点值

		//获取设备测点信息
		virtual int GetSpots(const std::string &board_resourceID) = 0;

		//设备调试
		virtual int Debug(const std::string &board_resourceID, const std::string &debug_id,
						  std::vector<std::shared_ptr<CommandLogInfo>> &logs) = 0;

		//测试连接
		virtual int TestConnection(const std::string &board_resourceID) = 0;

		//设置采集状态
		virtual int SetCollectStatus(const std::string &board_resourceID, bool is_collect) = 0;

		//获取设备状态
		virtual int GetStatus(const std::string &board_resourceID, std::shared_ptr<BoardStatus> &info) = 0;

		// 参数是动态库与前端约定
		virtual int AdvanceOperater(std::string board_id， std::string json);
	};
} // namespace xbrother
