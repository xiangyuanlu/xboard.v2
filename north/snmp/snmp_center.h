#pragma once

#include <iostream>
#include <memory>
#include <string>

#include "internal/pkg/platform/platform.h"
#include "internal/pkg/proto/north/north.pb.h"
#include "internal/pkg/queue/queue.h"
#include "mib_manager.h"
#include "snmp_service.h"

namespace xbrother {
namespace xboard {
using internal::pkg::proto::north::XnorthOption;

//负责调度
class SnmpCenter {
 public:
  //单例
  static SnmpCenter& GetInstance() {
    static SnmpCenter instance;
    return instance;
  }
  SnmpCenter(const SnmpCenter&) = delete;
  SnmpCenter& operator=(const SnmpCenter&) = delete;

 public:
  //框架接口 查看interface.cpp文件
  int InitNorth(INorthPlatform* pl);
  int FreeNorth();
  int AddOption(const XnorthOption& option);
  int UpdateOption(const XnorthOption& option);
  int DeleteOption(const XnorthOption& option);
  int StartOption(const XnorthOption& option);
  int StopOption(const XnorthOption& option);

  bool StartSnmp(std::string params);
  bool StopSnmp();

  std::string TransterOption(const XnorthOption& option);

 private:
  SnmpCenter();
  //从平台收取测点值 单独线程
  void RecvSpotValue();
  //交由mibmanager更新测点值
  void updateValue(std::shared_ptr<SpotValue> boardInfo,
                   std::shared_ptr<std::vector<SpotValue>> spotValues);
  //框架回调指针
  INorthPlatform* m_pl;
  // spotvalue缓存
  std::shared_ptr<xbrother::IQueue> m_valueQueue;
  //控制获取spotvalue
  bool m_runSpotValue;
};

}  // namespace xboard
}  // namespace xbrother
