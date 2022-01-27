#pragma once

#include <vector>

#ifdef CAKE_INCLUDE_BOARD_INFO
#include "spot_value.h"
#else
#include "pkg/boarddef/spot_value.h"
#endif

//采集平台提供给Agent的回调接口
class ISouthPlatform {
	public:
		//Agent推送数据给平台
		virtual int PushValue(const SpotValue &boardInfo, const std::vector<SpotValue> &spotsValue) = 0;

		//Agent从平台拿数据，比如策略运算Agent通过平台可获取设备的测点数据
		//注：策略APP拆分成策略运算和策略控制，运算以Agent形式挂在采集APP下面，控制以独立APP运行
		virtual int PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) = 0;

		//virtual bool PushAlarm(const Alarm &alarm) = 0;

		//Agent通过平台反向控制其他设备
		//--spot_id反向控制的测点ID
		//--value反向控制的测点值
		virtual int Control(const std::string &spot_id, const std::string &value) = 0;
};

//北向平台提供给北向代理的回调接口
class INorthPlatform {
	public:
		//获取一组测点的实时采集值，实现时务必通过push_back往values写数据
		//--ids一组测点ID
		//--values返回的测点值及状态
		virtual int GetValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) = 0;

		//获取一个测点的历史值
		//--id测点ID
		//--begin开始时间
		//--end结束时间
		//--values返回的测点历史值
		//virtual int GetHisValue(const std::string &id, uint64_t begin, uint64_t end, std::vector<SpotValue> &values) = 0;

		//获取历史告警
		//--begin开始时间
		//--end结束时间
		//--alarms返回的历史告警列表
		//virtual int GetHistAlarm(uint64_t begin, uint64_t end, std::vector<Alarm> &alarms) = 0;

		//设置测点值
		//--spot_id测点ID（拼接后的ID，包含board_id）
		//--value测点值
		virtual int Control(const std::string &spot_id, const std::string &value) = 0;

		//告警设置，对于下层支持告警确认，受理需要调用此接口
		//virtual int SetAlarm(const std::string &json) = 0;

		//修改下层配置信息
		//virtual int SetResource(const std::string &json) = 0:
};
