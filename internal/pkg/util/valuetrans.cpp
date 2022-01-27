#include "internal/pkg/util/valuetrans.h"

//将proto定义的SpotValue转换成Agent内部的SpotValue
void SpotValue_Proto2Agent(const internal::pkg::proto::common::SpotValue &sv1, SpotValue *sv2) {
	sv2->resource_id = sv1.resource_id();
	sv2->value = sv1.value();
	sv2->timestamp = sv1.time();
	sv2->status = (XbrotherStatus)sv1.status();
}

//将Agent内部的SpotValue转换成proto定义的SpotValue
void SpotValue_Agent2Proto(const SpotValue &sv1, internal::pkg::proto::common::SpotValue *sv2) {
	sv2->set_resource_id(sv1.resource_id);
	sv2->set_value(sv1.value);
	sv2->set_time(sv1.timestamp);
	sv2->set_status(sv1.status);
}
void SpotValue_Agent2Proto(const SpotValue &sv1, internal::pkg::proto::common::SpotValueKE *sv2) {
	sv2->set_resource_id(sv1.resource_id);
	sv2->set_real_value(sv1.value);
	sv2->set_timestamp(sv1.timestamp);
	sv2->set_status(sv1.status);
}
