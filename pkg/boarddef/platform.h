#pragma once

#include <unordered_map>
#include <vector>
#ifdef CAKE_INCLUDE_BOARD_INFO
#include "blob_info.h"
#include "spot_value.h"
#else
#include "pkg/boarddef/blob_info.h"
#include "pkg/boarddef/spot_value.h"
#endif

//采集平台提供给Agent的回调接口
class ISouthPlatform {
  public:
  // Agent推送数据给平台
  virtual int PushValue(const SpotValue &boardInfo, const std::vector<SpotValue> &spotsValue) = 0;

  // Agent从平台拿数据，比如策略运算Agent通过平台可获取设备的测点数据
  //注：策略APP拆分成策略运算和策略控制，运算以Agent形式挂在采集APP下面，控制以独立APP运行
  virtual int PullValue(const std::vector<std::string> &ids, std::vector<SpotValue> &values) = 0;

  // virtual bool PushAlarm(const Alarm &alarm) = 0;

  // Agent通过平台反向控制其他设备
  //--spot_id反向控制的测点ID
  //--value反向控制的测点值
  virtual int Control(const std::string &spot_id, const std::string &value) = 0;

  virtual IBlobPusher *BlobPusherCreate() = 0;
  virtual int BlobPusherDestory(IBlobPusher *bp) = 0;
  virtual int GetCollectConfig(std::unordered_map<std::string, std::string> &config) = 0;
  virtual int RoutedRPC(const std::string &param, const std::string &url, const std::string &request, std::string &response) = 0;
};
