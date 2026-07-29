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

  uint32_t lockTimeoutMs = 0;
  bool lockActivate = true;
  bool lockAlarmed_ = false;
  int64_t baselineMs_ = 0;
  int64_t lockAlarmSinceMs_ = 0;
  int64_t lastActivateMs_ = 0;
  uint32_t lockMinActivateMs = 0;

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
  static int64_t getMonotonicTimeNow();
  //设置所有报告控制块的使能状态
  void setEnableStatus(bool status);
  //报告使能自检,拉起未使能报告，存在正常报告返回true
  bool checkReport(bool resetWatchdog = true);
  int64_t MaxLocalRecvMs();
  bool DetectAndHandleLock();
  bool DiscoverProbeObject();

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
