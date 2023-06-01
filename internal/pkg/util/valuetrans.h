#pragma once

#include "internal/pkg/proto/common/common.pb.h"
#include "pkg/boarddef/spot_value.h"

//将proto定义的SpotValue转换成Agent内部的SpotValue
void SpotValue_Proto2Agent(const internal::pkg::proto::common::SpotValue &sv1, SpotValue *sv2);

//将Agent内部的SpotValue转换成proto定义的SpotValue
void SpotValue_Agent2Proto(const SpotValue &sv1, internal::pkg::proto::common::SpotValue *sv2);
void SpotValue_Agent2Proto(const SpotValue &sv1, internal::pkg::proto::common::SpotValueKE *sv2);
void SpotValueWeb_Agent2Proto(const SpotValue &sv1, internal::pkg::proto::common::SpotValueToWeb *sv2, int64_t substitute_time = 0, const std::string &substitute_value = "-");