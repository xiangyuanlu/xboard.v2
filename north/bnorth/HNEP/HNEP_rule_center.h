// #pragma once
// #include <nlohmann/json.hpp>
// #include <set>
// #include <string>
// #include <unordered_map>

// #include "src/b_define.h"

// namespace xbrother {
// namespace xboard {
// struct HNEPResourceData {
//   // DeviceID,设备名称,设备类型,设备子类型,设备型号,设备品牌,额定容量,版本,启用时间,设备描述信息,预留字段,
//   // SignalID,SignalNumber,信号名称,SignalType,信号类型,NMAlarmID,ResourceID,状态码,运算符,OptionID,
//   //
//   告警级别,告警门限,告警开始延时(单位:秒),告警结束延时(单位:秒),存储周期(单位:分钟),变化绝对阀值,百分比阀值(单位:%),RefTime
//   std::string DeviceID;        //设备ID
//   std::string DeviceName;      //设备名称
//   std::string DeviceType;      //设备类型
//   std::string DeviceSubType;   //设备子类型
//   std::string DeviceModel;     //设备型号
//   std::string DeviceBrand;     //设备品牌
//   std::string RatedCapacity;   //额定容量
//   std::string Version;         //版本
//   std::string BeginRunTime;    //启用时间
//   std::string DevDescribe;     //设备描述
//   std::string SignalID;        //信号ID
//   std::string SignalNumber;    //信号序号
//   std::string SignalName;      //信号名称
//   std::string SignalType;      //信号类型
//   std::string NMAlarmID;       //告警编号
//   std::string ResourceID;      //测点ID
//   std::string StatusCode;      //状态码
//   std::string Operator;        //运算符
//   std::string OptionID;        //选用模型ID
//   std::string AlarmLevel;      //告警等级
//   std::string AlarmThreshold;  //告警阈值
//   std::string StartDelay;      //告警开始延时(单位:秒)
//   std::string EndDelay;        //告警结束延时(单位:秒)
//   std::string Period;          //存储周期(单位:分钟)
//   std::string AbsoluteVal;     //变化绝对阀值
//   std::string RelativeVal;     //百分比阀值(单位:%)
//   std::string ReftTime;        //存储参考时间
// };

// class HNEPRuleDataMgr {
//  public:
//   HNEPRuleDataMgr() = default;
//   ~HNEPRuleDataMgr() = default;

//   bool ResetResource();

//   bool GetRuleData(const std::string &id, HNEPResourceData &data);  //获取一个测点的资源信息

//   bool SetRuleData(const std::string &id, const HNEPResourceData &data);

//   bool GetDecivceRules(const std::string &deviceId, std::vector<HNEPResourceData> &resources);
//   //获取一个设备的资源信息

//   bool GetDevices(std::set<std::string> &devices);

//   void AddRuleData(const std::string &id, const HNEPResourceData &data) { m_mapResource[id] = data; }

//   void AddDevices(const std::string &device) { m_devices.insert(device); }

//   std::string GetAllAlarmRuleStr();

//   std::string GetAllStorageRuleStr();

//  private:
//   std::unordered_map<std::string, HNEPResourceData> m_mapResource;
//   std::set<std::string> m_devices;
// };

// }  // namespace xboard
// }  // namespace xbrother