#include "internal/pkg/util/valuetrans.h"

//将proto定义的SpotValue转换成Agent内部的SpotValue
void SpotValue_Proto2Agent(const internal::pkg::proto::common::SpotValue &sv1, SpotValue *sv2) {
  sv2->resource_id = sv1.resource_id();
  sv2->value = sv1.value();
  sv2->timestamp = sv1.time();
  sv2->status = (XbrotherStatus)sv1.status();
  sv2->time_ms = sv1.time_ms();
  sv2->quality = sv1.quality();
  sv2->labels = sv1.labels();
  sv2->collect_ms = sv1.collect_ms();
  sv2->reserve3   = sv1.substitute();
  sv2->reserve4   = sv1.simulation();
  sv2->reserve1 = sv1.reason();
}

//将Agent内部的SpotValue转换成proto定义的SpotValue
void SpotValue_Agent2Proto(const SpotValue &sv1, internal::pkg::proto::common::SpotValue *sv2) {
  sv2->set_resource_id(sv1.resource_id);
  sv2->set_value(sv1.value);
  sv2->set_time(sv1.timestamp);
  sv2->set_status(sv1.status);
  sv2->set_time_ms(sv1.time_ms);
  sv2->set_quality(sv1.quality);
  sv2->set_labels(sv1.labels);
  sv2->set_collect_ms(sv1.collect_ms);
  sv2->set_substitute(sv1.reserve3);
  sv2->set_simulation(sv1.reserve4);
  sv2->set_reason(sv1.reserve1);
}

void SpotValue_Agent2Proto(const SpotValue &sv1, internal::pkg::proto::common::SpotValueKE *sv2) {
  sv2->set_resource_id(sv1.resource_id);
  sv2->set_real_value(sv1.value);
  sv2->set_timestamp(sv1.timestamp);
  sv2->set_status(sv1.status);
  sv2->set_time_ms(sv1.time_ms);
  sv2->set_quality(sv1.quality);
  sv2->set_labels(sv1.labels);
  sv2->set_collect_ms(sv1.collect_ms);
  sv2->set_substitute(sv1.reserve3);
  sv2->set_simulation(sv1.reserve4);
  sv2->set_reason(sv1.reserve1);
}

void SpotValueWeb_Agent2Proto(const SpotValue &sv1, internal::pkg::proto::common::SpotValueToWeb *sv2, int64_t substitute_time, const std::string &substitute_value) {
  sv2->set_resource_id(sv1.resource_id);
  sv2->set_value(sv1.value);
  sv2->set_time(sv1.timestamp);
  sv2->set_status(sv1.status);
  sv2->set_time_ms(sv1.time_ms);
  sv2->set_quality(sv1.quality);
  sv2->set_labels(sv1.labels);
  sv2->set_substitute_time(substitute_time);
  sv2->set_substitute_value(substitute_value);
  sv2->set_reason(sv1.reserve1);
}
