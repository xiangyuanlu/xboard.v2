

#pragma once

#include <board_info.h>
#include <command.h>
#include <spot_value.h>

#include <atomic>

class BoardState {
  public:
  BoardState();
  void UpdateParam(const std::string& params);
  XbrotherStatus Value();
  void SetCommandState(const std::string& resId, Command& cmd);

  void StopCollet();
  void StartCollect();
  void virDevInterrupt();  // 虚拟设备模拟中断
  void virDevNormal();     // 虚拟设备模拟中断恢复

  private:
  std::atomic<int> errNum_{0};  //连续错误次数
  int CfgNum_{5};               //用户配置的连续出错次数
  InterruptRule rule_{InterruptRule::IRTCommandError};
  XbrotherStatus xStsPrev_{XbrotherStatus::UnKown};
  XbrotherStatus xSts_{XbrotherStatus::UnKown};
};