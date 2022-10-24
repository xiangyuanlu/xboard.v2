#pragma once
#include <shared_mutex>
#include <string>

#include "internal/app/event/event_struct.h"
#include "internal/app/event/processor.h"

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
  int Unmarshal(std::string& name) override { return 0; }
  //处理
  int Process(const SpotValue& spot, const Rules& rules) override;

 public:
  static void AlarmTimeOut(void* param);
  static void RecoverTimeOut(void* param);

 private:
  unordered_map<std::string, ThresholdState> m_mapState;
  unordered_map<std::string, STimerNode*> m_mapAlrmTimer;
  unordered_map<std::string, STimerNode*> m_mapRecoverTimer;
};

//变化算法事件生成器
class ChangeEventPlugin : public IProcessor {
 public:
  ChangeEventPlugin() {}
  ~ChangeEventPlugin() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(std::string& name) override { return 0; }
  //处理
  int Process(const SpotValue& spot, const Rules& rules) override;

 private:
  std::unordered_map<std::string, SpotValue> m_mapLastValue;
};

//状态事件生成器
class StatusEventPlaugin : public IProcessor {
 public:
  StatusEventPlaugin() {}
  ~StatusEventPlaugin() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(std::string& name) override { return 0; }
  //处理
  int Process(const SpotValue& spot, const Rules& rules) override;

 private:
  std::unordered_map<std::string, SpotValue> m_mapLastValue;
};

// SOE事件生成器
class SOEEventPlugin : public IProcessor {
 public:
  SOEEventPlugin() {}
  ~SOEEventPlugin() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(std::string& name) override { return 0; }
  //处理
  int Process(const SpotValue& spot, const Rules& rules) override;
};

//丢失事件生成器
class LostEventPlugin : public IProcessor {
 public:
  LostEventPlugin() {}
  ~LostEventPlugin() {}

  //初始化
  int Init() override { return 0; }
  //反初始化
  int Unmarshal(std::string& name) override { return 0; }
  //处理
  int Process(const SpotValue& spot, const Rules& rules) override;

 private:
  std::unordered_map<std::string, SpotValue> m_mapLastValue;
};

}  // namespace xboard
}  // namespace xbrother
