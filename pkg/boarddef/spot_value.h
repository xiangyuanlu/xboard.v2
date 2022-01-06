#pragma once

#include <string>
#include <variant>

enum XbrotherStatus : unsigned char
{
	CommunicationError,
	Normal,
	Higher,
	AbnormalValue,
	Lower,
	ErrorData,
	Confirm,
	Event,
	StopCollectStatus = 30
};

enum XbrotherValueType : unsigned char
{
	VInt = 1,
	VFloat,
	VString
};

// 1：参数（analog），2：状态(digit)，3：控制(control)，4：告警(alarm)，5：配置(config)
enum XbrotherSpotType : unsigned char
{
	SAnalog = 1,
	SDigit,
	SControl,
	SAlarm,
	SConfig
};

struct SpotValue
{
	std::string resource_id;
	std::variant<int64_t, double, std::string> value;
	XbrotherStatus status;
	uint64_t timestamp;

	std::string ValueToString()
	{
		switch (value.index())
		{
		case 0:
			return std::to_string(std::get<0>(value));
		case 1:
			return std::to_string(std::get<1>(value));
		case 2:
			return std::get<2>(value);
		}
		return "";
	}
};
