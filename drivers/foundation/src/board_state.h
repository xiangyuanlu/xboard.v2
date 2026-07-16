

#pragma once

#include <board_info.h>
#include <command.h>
#include <spot_value.h>

#include <atomic>
#include <set>

class BoardState {
  public:
  BoardState();
  void UpdateParam(const std::string& params);
  XbrotherStatus Value();
  void SetCommandState(const std::string& resId, Command& cmd);

  void StopCollet();
  void StartCollect();
  void virDevInterrupt();  // 虚拟设备模拟中断

  void virDevNormal();  // 虚拟设备模拟中断恢复

  // 维护期标志：UpdateBoard/DelBoard 等用户主动操作期间置为 true，
  // 上层业务在 collect 入口检测到则跳过推送，避免误报"设备中断"
  void SetMaintenance(bool flag);
  bool IsInMaintenance() const;


  bool IsEnableValueRule();
  int CfgNum_{5};               //用户配置的连续出错次数

 private:
  std::atomic<int> errNum_{0};  //连续错误次数
  // int CfgNum_{5};               //用户配置的连续出错次数
  bool enableValueRule_;        //是否开启异常值判断
  std::vector<double> errValues_;//用户定义的异常值
  int errSpotCount_{1};         //用户配置的采集到错误值的测点数量
  InterruptRule rule_{InterruptRule::IRTCommandError};
  XbrotherStatus xStsPrev_{XbrotherStatus::UnKown};
  XbrotherStatus xSts_{XbrotherStatus::UnKown};
  std::set<uint32_t> errorcmd_;
  std::atomic<bool> inMaintenance_{false};  // 维护期标志
};