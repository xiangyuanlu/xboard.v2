// 缓存
#pragma once

#include <string>
#include <unordered_map>

namespace xbrother {
namespace xboard {

//设备信息索引，无需包含ID的索引(在设备、测点对象里已提供)
class CTCCResourceIndexer {
 public:
  CTCCResourceIndexer() = default;
  bool Load(std::unordered_map<std::string, int>& sourceIndex);

  int DeviceName() const { return m_DeviceName; }
  int DeviceHLType() const { return m_DeviceHLType; }
  int DeviceType() const { return m_DeviceType; }

  int SPName() const { return m_SPName; }
  int SpNiceName() const { return m_SpNiceName; }
  int SPType() const { return m_SPType; }
  int Unit() const { return m_Unit; }
  int SignalType() const { return m_SignalType; }
  int AlarmMeaning() const { return m_AlarmMeaning; }
  int NormalMeaning() const { return m_NormalMeaning; }
  int MapperValue() const { return m_mapperValue; }

  int Operator() const { return m_alarmOperator; }
  int OptionID() const { return m_optionID; }
  int AlarmLevel() const { return m_alarmLevel; }
  int AlarmThreshold() const { return m_alarmThreshold; }
  int StartDelay() const { return m_startDelay; }
  int EndDelay() const { return m_endDelay; }
  int Period() const { return m_period; }
  int AbsoluteVal() const { return m_absoluteVal; }
  int RelativeVal() const { return m_relativeVal; }
  int Hysteresis() const { return m_hysteresis; }

 private:
  int m_DeviceName;
  int m_DeviceHLType;
  int m_DeviceType;

  int m_SPName;
  int m_SpNiceName;
  int m_SPType;
  int m_Unit;
  int m_SignalType;
  int m_AlarmMeaning;
  int m_NormalMeaning;
  int m_mapperValue;     //状态码
  int m_alarmOperator;   //运算符
  int m_optionID;        // OptionID
  int m_alarmLevel;      //告警级别
  int m_alarmThreshold;  //告警门限
  int m_startDelay;      //告警开始延时(单位:秒)
  int m_endDelay;        //告警结束延时(单位:秒)
  int m_period;          //存储周期(单位:分钟)
  int m_absoluteVal;     //变化绝对阀值
  int m_relativeVal;     //百分比阀值(单位:%)
  int m_hysteresis;      //告警回差
};

}  // namespace xboard
}  // namespace xbrother