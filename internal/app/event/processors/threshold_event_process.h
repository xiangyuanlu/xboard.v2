#pragma once
#include <shared_mutex>
#include <string>

#include "internal/app/event/event_struct.h"
#include "internal/app/event/processors/processor.h"
#include "pkg/util/timer/timer.h"
using namespace xbrother::util;

namespace xbrother {
namespace xboard {

//静态阈值算法事件生成器
class ThresholdEventProcesss : public IProcessor {
  enum ThresholdState { Ready = 0,
                        PreAlarm,
                        Alarm,
                        PreRecover };
  enum CompareType { AlarmCompare = 0,
                     RecoveCompare };

 public:
  ThresholdEventProcesss() {}
  ~ThresholdEventProcesss() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(const std::string& rule) override;
  //处理
  int Process(const SpotValue& spot) override;

 public:
  static void AlarmTimeOut(void* param);
  static void RecoverTimeOut(void* param);
  int MakeEvent(bool alarm);
  void SetCurStatus(ThresholdState status);
  void GetCurStatus(ThresholdState& status);
  void SetAlarmTimerNode(STimerNode* alarmTimer);
  STimerNode* GetAlarmTimerNode();
  void SetRecoverTimerNode(STimerNode* recoverTimer);
  STimerNode* GetRecoverTimerNode();

 private:
  bool Compare(const CompareType& type, float value);
  void ReadyStatus(float value, bool& alarm);
  void PreAlarmStatus(float value);
  void Alarmstatus(float value, bool& recove);
  void PreRecoverStatus(float value);

 private:
  ThresholdRule m_valueRule{};
  ThresholdState m_curState{};
  SpotValue m_lastValue{};
  STimerNode* m_alrmTimer{NULL};
  STimerNode* m_recoverTimer{NULL};
  std::string m_AlarmeventID{""};
  std::mutex m_mutexStatus;
  std::mutex m_mutexAlarm;
  std::mutex m_mutexRecover;
};
}  // namespace xboard
}  // namespace xbrother
