#pragma once

#include "internal/pkg/proto/board.pb.h"

#include "pkg/boarddef/spot_value.h"

//将proto定义的SpotValue转换成Agent内部的SpotValue
int SpotValue_Proto2Agent(const board::SpotValue &sv1, SpotValue *sv2);

//将Agent内部的SpotValue转换成proto定义的SpotValue
int SpotValue_Agent2Proto(const SpotValue &sv1, board::SpotValue *sv2);
int SpotValue_Agent2Proto(const SpotValue &sv1, board::SpotValueKE *sv2);
