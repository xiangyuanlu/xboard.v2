#pragma once

#include <vector>
#include "spot_value.h"

class IPlatform {
	public:
		virtual bool PushValue(const std::vector<SpotValue> &values) = 0;
		//virtual bool PushAlarm(const Alarm &alarm) = 0;
};
