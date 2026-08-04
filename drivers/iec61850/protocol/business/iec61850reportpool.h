//
// Created by QT-20210609 on 2022/4/19.
//
#pragma once

#include <memory>
#include <string>
#include <thread>
#include <unordered_map>

#include "../iec61850Interface.h"
#include "board.h"
#include "iec61850basebusiness.h"
#include "iec61850report.h"

class IEC61850Agent;
class IEC61850Board;
class IEC61850Model;
class iec61850ReadSpot;
class IEC61850reportpool : public IEC61850baseBusiness {
 public:
  bool run = false;
  std::mutex runMutex;
  uint32_t interval_ms = 1000;
  int GiErrCount = 0;  //总召失败计数器，超过5次失败重新使能
  std::unordered_map<std::string, std::shared_ptr<ReportController>> Pool;
  int64_t lastTime = 0;  //上一次执行总召的时间；
  std::string instance;
  std::string timezone;
  bool createDefaultRCB;
  bool toBeRestore = false;
  uint32_t gi_interval_ms = 1000;
  int64_t lastGiTime = 0;  //上一次执行总召的时间；

  // ---- 无报告超时检测（报告锁死检测）----
  // 仅告警与重订阅恢复，不调用 virDevInterrupt()、不修改 BoardState，
  // 保证采集/总召/自恢复流程不被告警本身打断。
  // 状态仅在 collect() 调度线程内读写，无需加锁。
  enum class ReportWatchState { Watching, Alarmed, Recovering, Suspended };
  ReportWatchState watchState_ = ReportWatchState::Suspended;
  int64_t watchBaseSteadyMs = 0;       //计时起点：订阅成功/恢复采集时刻
  int64_t lastRecoverTrySteadyMs = 0;  //上次重订阅（激活）尝试时刻
  int64_t alarmAtSteadyMs = 0;         //进入锁死告警的时刻
  bool lockDetectEnable_ = true;       //检测总开关 reportLockDetect
  int64_t lockTimeoutMs_ = 300000;     //告警阈值 reportLockTimeoutMs，默认5分钟
  int64_t recoverIntervalMs_ = 60000;  //激活间隔 reportRecoverIntervalMs，默认60s


  IEC61850reportpool(std::shared_ptr<IEC61850Model> model);
  ~IEC61850reportpool();

  IedClientError AddReportFromRef(std::string& ref, const std::string& rptId);
  IedClientError EnableAll();
  IedClientError GIALL();
  IedClientError InstallAll(ReportCallbackFunction Func, void* parameter);
  bool isRun();

  //当通信中断时发送中断测点数据
  void PushCommunicationError(enum XbrotherStatus status);
  void PushCommunicationError(const std::string& report, enum XbrotherStatus status);
  void PushCommunicationNormal(enum XbrotherStatus status);
  static int64_t getMillisecondTimeNow();
  //设置所有报告控制块的使能状态
  void setEnableStatus(bool status);
  //报告使能自检,拉起未使能报告，存在正常报告返回true
  bool checkReport();
  //本地单调时钟毫秒数，不受人工校时/时区调整影响
  static int64_t getSteadyMs();
  //无报告超时检测状态机，在 collect() 各项 guard 通过后调用
  void ReportLockWatch();

  bool start() override;
  bool exit() override;
  bool restart() override;
  bool collect() override;

  static std::pair<std::string, std::shared_ptr<iec61850::IBusiness>> build(
      std::shared_ptr<IEC61850Board> iec61850Board);
};
void reportCallbackFunction(void* parameter, ClientReport report);
void MmsvalueToString(std::shared_ptr<Board> board, iec61850ReadSpot& spotinfo, MmsValue* origin, std::variant<int64_t, double, std::string>& result);
void setSpotQuality(SpotValue& spot, Quality& quality);
