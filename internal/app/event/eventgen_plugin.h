#pragma once
#include <shared_mutex>
#include <string>

#include "internal/app/event/event_struct.h"
#include "internal/app/event/processor.h"
#include "internal/app/event/timer.h"

namespace xbrother {
namespace xboard {

//静态阈值算法事件生成器
class ThresholdEventPlugin : public IProcessor {
  enum ThresholdState { Ready = 0, PreAlarm, Alarm, PreRecover };

 public:
  ThresholdEventPlugin() {}
  ~ThresholdEventPlugin() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(const std::string& rule) override;
  //处理
  int Process(const SpotValue& spot) override;

 public:
  static void AlarmTimeOut(void* param);
  static void RecoverTimeOut(void* param);

  void SetRule(const VauleRlue& rule) { m_valueRule = rule; }
  int MakeEvent(bool alarm);

 private:
  bool AlarmCompare(int value);
  bool RecoveCompare(int value);

 public:
  VauleRlue m_valueRule{};
  ThresholdState m_curState{};
  SpotValue m_lastValue{};
  STimerNode* m_alrmTimer{nullptr};
  STimerNode* m_recoverTimer{nullptr};
  std::string m_AlarmeventID{""};
};

//变化算法事件生成器
class ChangeEventPlugin : public IProcessor {
 public:
  ChangeEventPlugin() {}
  ~ChangeEventPlugin() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(const std::string& rule) override;
  //处理
  int Process(const SpotValue& spot) override;
  void SetRule(const ChangeRule& rule) { m_changeRule = rule; }

 private:
  ChangeRule m_changeRule{};
  SpotValue m_lastValue{};
};

//状态事件生成器
class StatusEventPlaugin : public IProcessor {
 public:
  StatusEventPlaugin() {}
  ~StatusEventPlaugin() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(const std::string& rule) override { return 0; };
  //处理
  int Process(const SpotValue& spot) override;

 public:
  void SetRule(const FilterRule& rule) { m_filterRule = rule; }

 private:
  FilterRule m_filterRule{};
  SpotValue m_mapLastValue{};
  std::string m_eventID{""};
};

// SOE事件生成器
class SOEEventPlugin : public IProcessor {
 public:
  SOEEventPlugin() {}
  ~SOEEventPlugin() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(const std::string& rule) override { return 0; };
  //处理
  int Process(const SpotValue& spot) override;
};

//丢失事件生成器
class LostEventPlugin : public IProcessor {
 public:
  LostEventPlugin() {}
  ~LostEventPlugin() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(const std::string& rule) override { return 0; };
  //处理
  int Process(const SpotValue& spot) override;

 private:
  SpotValue m_lastValue{};
  std::string m_eventID{""};
};

}  // namespace xboard
}  // namespace xbrother
