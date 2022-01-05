#include "valuetrans.h"

#include "pkg/error/error_code.h"

//将proto定义的SpotValue转换成Agent内部的SpotValue
int SpotValue_Proto2Agent(const board::SpotValue &sv1, SpotValue *sv2) {
	if (sv1.has_int64Value()) {
		sv2->value = sv1.int64Value();
	} else if (sv1.has_doubleValue()) {
		sv2->value = sv1.doubleValue();
	} else if (sv1.has_stringValue()) {
		sv2->value = sv1.stringValue();
	} else {
		return PARAMS_ERROR;
	}

	sv2->resource_id = sv1.resource_id();
	sv2->timestamp = sv1.time();
	sv2->status = sv1.status();

	return SUCCESS_X;
}

//将Agent内部的SpotValue转换成proto定义的SpotValue
int SpotValue_Agent2Proto(const SpotValue &sv1, board::SpotValue *sv2) {
	switch (sv1.value.index()) {
		case 0:
			sv2->set_int64Value(std::get<0>(sv1.value));
		case 1:
			sv2->set_doubleValue(std::get<1>(sv1.value));
		case 2:
			sv2->set_stringValue(std::get<2>(sv1.value));
		default:
			return PARAMS_ERROR;
	}

	sv2->set_resource_id(sv1.resource_id);
	sv2->set_time(sv1.timestamp);
	sv2->set_status(sv1.status);

	return SUCCESS_X;
}
