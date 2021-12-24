#pragma once

#include <string>
#include <variant>

enum XbrotherStatus : unsigned char {
	CommunicationError,
	Normal,
	Higher,
	AbnormalValue,
	Lower,
	ErrorData,
	Confirm,
	Event,
	StopCollect = 30
};

struct SpotValue {
	std::string resource_id;
	std::variant<int64_t, double, std::string> value;
	XbrotherStatus status;
	uint64_t timestamp;

	std::string ValueToString() {
		switch (value.index()) {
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

