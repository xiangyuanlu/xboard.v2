#pragma once

#include <iostream>
#include <memory>
#include <string>

#include "north_util.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "mqtt_client.h"
#include "mqtt_client_mgr.h"
#include "pkg/boarddef/board_info.h"
#include "pkg/boarddef/platform.h"
#include "pkg/util/log/log.h"


namespace xbrother {
namespace xboard {

using internal::pkg::proto::north::XnorthOption;

class MqttClientMgr;
//负责调度
class MqttCenter {
  private:
  //业务变量
  std::shared_ptr<MqttClientMgr> m_clientMgr;
  INorthPlatform* m_pl;

  private:
  static MqttCenter* m_instance;
  MqttCenter(/* args */);

  public:
  //单例
  static MqttCenter& GetInstance() {
    static MqttCenter instance;
    return instance;
  }
  ~MqttCenter();
  MqttCenter(const MqttCenter&) = delete;
  MqttCenter& operator=(const MqttCenter&) = delete;

  public:
  //框架接口 查看interface.cpp文件
  int InitNorth(INorthPlatform* pl);
  int FreeNorth();
  int AddOption(const XnorthOption& option);
  // int UpdateOption(const XnorthOption& option);
  int DeleteOption(const XnorthOption& option);
  int PushValue(const SpotValue& boardInfo, const std::vector<SpotValue>& spotValue);
  int PushResource(const BoardInfo& resource);
  int PushResource2();
  // int StartOption(const XnorthOption& option);
  // int StopOption(const XnorthOption& option);

  public:
  //下行设置测点值 待平台实现
  int Control(const std::string& spot_id, const std::string& value);
  //下行获取测点信息 待平台实现
  int GetResource();
};

}  // namespace xboard
}  // namespace xbrother
