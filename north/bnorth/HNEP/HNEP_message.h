
/*
PS：
 1报文参数结构体定义;所有直接交互的参数结构体务必与Info为同一节点
 2如果值类型不为string，序列化时必定生成一个非空值，除非设置默认值时不生成相应的Key信息
 */
#pragma once
#include <nlohmann/json.hpp>

#include "HNEP_define.h"
#include "resource/resource_container.h"
#include "resource/resource_editor.h"
#include "third_party/xpack-1.0.2/xml.h"

namespace xbrother {
namespace xboard {

/************************ 基础类型 ************************/

struct IDInfo {
  IDInfo() = default;
  IDInfo(const std::string& id) : ID(id) {}
  std::string ID;
  XPACK(X(F(ATTR), ID));
};

struct SUInfo {
  std::string SUID;
  XPACK(O(SUID));
};

struct TimeInfo {
  short Year;
  short Month;
  short Day;
  short Hour;
  short Minute;
  short Second;
  XPACK(O(Year, Month, Day, Hour, Minute, Second));
};

//设备采集点标识
struct TSignalMeasurementId {
  std::string ID;            //监控点ID
  std::string SignalNumber;  //同设备同类监控点顺序号
  XPACK(O(ID, SignalNumber));
};

//信号量的值的结构
struct TSemaphore : public ISpotContainer<SpotAttr> {
  std::string ID;           // 监控点ID
  std::string MeasuredVal;  // 实测值。该字段对所有类型的信号数据均有效；当出现在SC->SU操作中时，该字段置为“NULL”
  std::string SetupVal;  // 设置值。该字段只适用于遥调和遥控信号，并且只在SC->SU操作中有效，其余情况下置为“NULL”
  std::string Time;      // 时间，格式YYYY-MM-DD<SPACE键>hh:mm:ss（采用24小时的时间制式）
  std::string SignalNumber;  // 同设备同类监控点顺序号
  EnumType Type;             // 数据类型
  EnumState Status;          // 状态

  bool LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) final;
  std::string GetSPID() const;

  XPACK(X(F(ATTR), Type, ID, SignalNumber, MeasuredVal, SetupVal, Status, Time));
};

//信号量的门限值的结构

struct TThresholdInfo : public ISpotContainer<SpotAttr>, public ISpotEditor<SpotAttr> {
  std::string ID;            // 监控点ID
  std::string NMAlarmID;     // 网管告警编号（告警标准化编号）
  float Threshold;           // 告警门限值
  std::string SignalNumber;  // 同设备同类监控点顺序号
  EnumType Type;             // 数据类型
  EnumLevel AlarmLevel;      // 告警等级

  bool LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) final;
  std::string GetSPID() const;

  void SetSpot(SpotResource<SpotAttr>& spotResource) final;

  XPACK(X(F(ATTR), Type, ID, SignalNumber, Threshold, AlarmLevel, NMAlarmID));
};

struct TStorageRuleInfo : public ISpotContainer<SpotAttr>, public ISpotEditor<SpotAttr> {
  std::string ID;            //监控点ID
  float AbsoluteVal;         //绝对阀值注3
  float RelativeVal;         //百分比阀值注3
  long StorageInterval;      //存储时间间隔（单位：分钟）
  std::string SignalNumber;  //同设备同类监控点顺序号
  EnumType Type;             //数据类型
  std::string StorageRefTime;  //存储参考时间，格式YYYY-MM-DD<SPACE键>hh:mm:ss（采用24小时的时间制式）

  bool LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) final;
  std::string GetSPID() const;

  void SetSpot(SpotResource<SpotAttr>& spotResource) final;
  XPACK(X(F(ATTR), Type, ID, SignalNumber, AbsoluteVal, RelativeVal, StorageInterval, StorageRefTime));
};

//告警消息的结构
struct TAlarm {
  std::string localID;      //本地用于标识的ID，不是报文的组成部分
  std::string ID;           //监控点ID，对于非监控点越限类告警，该参数取值为“NULL”
  std::string SeriaNo;      //告警序号
  std::string NMAlarmID;    //网管告警编号（告警标准化编号）
  std::string DeviceID;     //设备ID
  std::string AlarmTime;    //告警时间，YYYY-MM-DD<SPACE键>hh:mm:ss（采用24小时的时间制式）
  std::string AlarmDesc;    //告警的事件描述
  std::string AlarmRemark;  //预留字段
  float EventValue;         //告警触发值。对于非监控点越限类告警，该字段置空。
  std::string SignalNumber;  //同设备同类监控点顺序号，对于非监控点越限类告警，该参数取值为“NULL”
  EnumLevel AlarmLevel;   //告警级别
  std::string AlarmFlag;  //告警标志

  TAlarm() = default;
  //用于调试报文构造
  TAlarm(const nlohmann::json& args)
      : ID(args["ID"]),
        SeriaNo(args["SeriaNo"]),
        NMAlarmID(args["NMAlarmID"]),
        DeviceID(args["DeviceID"]),
        AlarmTime(args["AlarmTime"]),
        AlarmDesc(args["AlarmDesc"]),
        AlarmRemark(args["AlarmRemark"]),
        EventValue(atof(args["EventValue"].get<std::string>().c_str())),
        SignalNumber(args["SignalNumber"]),
        AlarmLevel(EnumLevel(atoi(args["AlarmLevel"].get<std::string>().c_str()))),
        AlarmFlag(args["AlarmFlag"]) {}

  XPACK(O(SeriaNo, NMAlarmID, DeviceID, ID, SignalNumber, AlarmTime, AlarmLevel, AlarmFlag, AlarmDesc, EventValue,
          AlarmRemark));
};

// SU状态参数
struct TSUStatus {
  std::string CPUUsage;       // CPU使用率
  std::string MEMUsage;       // 内存使用率
  std::string HardDiskUsage;  // SU硬盘占用率（含SD卡等存储介质）
  XPACK(O(CPUUsage, MEMUsage, HardDiskUsage));
};

//监控点信号配置信息
struct TSignal : public ISpotContainer<SpotAttr>, public ISpotEditor<SpotAttr> {
  std::string SignalName;  //信号名称
  std::string ID;          //监控点ID
  std::string SignalNumber;  //同设备同类监控点顺序号，对于非监控点越限类告警，该参数取值为“NULL”
  float Threshold;        //门限值
  EnumType Type;          //数据类型
  EnumLevel AlarmLevel;   //告警级别
  std::string NMAlarmID;  //网管告警编号

  bool LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) final;
  std::string GetSPID() const;

  void SetSpot(SpotResource<SpotAttr>& spotResource) final;

  TSignal() = default;
  //用于调试报文构造
  TSignal(const nlohmann::json& args)
      : SignalName(args["SignalName"]),
        ID(args["ID"]),
        SignalNumber(args["SignalNumber"]),
        Threshold(atof(args["Threshold"].get<std::string>().c_str())),
        Type(EnumType(atoi(args["Type"].get<std::string>().c_str()))),
        AlarmLevel(EnumLevel(atoi(args["AlarmLevel"].get<std::string>().c_str()))),
        NMAlarmID(args["NMAlarmID"]) {}

  XPACK(X(F(ATTR), ID, SignalNumber, SignalName, Type, Threshold, AlarmLevel, NMAlarmID));
};

//监控点信号配置列表
struct TSignalList {
  int Count;
  std::vector<TSignal> Signals;
  XPACK(X(F(ATTR), Count), A(Signals, "xml:Signal,sbs"));
};

//监控对象配置信息
struct TDevConf : public IResourceContainer<SpotAttr, DeviceAttr>, public IDeviceEditor<SpotAttr, DeviceAttr> {
  std::string DeviceID;       //设备ID
  std::string DeviceName;     //设备名称
  std::string SiteID;         //所属站点编码
  std::string RoomID;         // SU物理机房编码
  std::string SiteName;       //设备所在的站点名称
  std::string RoomName;       //设备所在的机房名称
  std::string DeviceType;     //设备类型（按动环标准化定义）
  std::string DeviceSubType;  //设备子类型（按动环标准化定义）
  std::string Model;          //设备型号
  std::string Brand;          //设备品牌
  float RatedCapacity;        //额定容量
  std::string Version;        //版本
  std::string BeginRunTime;   //启用时间
  std::string DevDescribe;    //设备描述信息（包含设备的安装位置）
  std::string ConfRemark;     //配置预留字段

  TSignalList Signals;  //监控点信号配置信息

  TDevConf() = default;
  //用于调试报文构造
  TDevConf(const nlohmann::json& args)
      : DeviceID(args["DeviceID"]),
        DeviceName(args["DeviceName"]),
        SiteID(args["SiteID"]),
        RoomID(args["RoomID"]),
        SiteName(args["SiteName"]),
        RoomName(args["RoomName"]),
        DeviceType(args["DeviceType"]),
        DeviceSubType(args["DeviceSubType"]),
        Model(args["Model"]),
        Brand(args["Brand"]),
        RatedCapacity(atof(args["RatedCapacity"].get<std::string>().c_str())),
        Version(args["Version"]),
        BeginRunTime(args["BeginRunTime"]),
        DevDescribe(args["DevDescribe"]),
        ConfRemark(args["ConfRemark"]),
        Signals() {}

  bool LoadDeviceSpots(const DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>& node) final;

  void SetDevice(DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>& node) final;

  XPACK(X(F(ATTR), DeviceID, DeviceName, SiteID, RoomID, SiteName, RoomName, DeviceType, DeviceSubType, Model, Brand,
          RatedCapacity, Version, BeginRunTime, DevDescribe, ConfRemark),
        O(Signals));
};

/************************ 通用 ************************/

// SU也不需要的空值回复
struct EmptyACKInfo {
  EnumResult Result;         // 1:SUCCESS或 0:FAILURE
  std::string FailureCause;  // 失败原因
  XPACK(O(Result, FailureCause));
};

//带有SUID和Values
template <typename T>
struct SimpleValuesInfo {
  std::string SUID;  // SU编码
  T Values;          // 值类型
  XPACK(O(SUID, Values));
};

//通用回复值报文
template <typename T = void>
struct CommonACKInfo {
  EnumResult Result;         // 1:SUCCESS或 0:FAILURE
  std::string SUID;          // SU编码
  std::string FailureCause;  // 失败原因
  T Values;                  // 值列表
  XPACK(O(Result, SUID, FailureCause, Values));
};

//空值回复特化
template <>
struct CommonACKInfo<void> {
  EnumResult Result;         // 1:SUCCESS或 0:FAILURE
  std::string SUID;          // SU编码
  std::string FailureCause;  // 失败原因
  XPACK(O(Result, SUID, FailureCause));
};

template <typename T>
struct DeviceListACKInfo {
  EnumResult Result;         // 1:SUCCESS或 0:FAILURE
  std::string SUID;          // SU编码
  std::string FailureCause;  // 失败原因
  std::vector<T> devices;    // 设备列表
  XPACK(O(Result, SUID, FailureCause), A(devices, "xml:DeviceList,vl@Device"));
};

//设备列表
template <typename T>
struct DeviceList {
  std::vector<T> devices;  // 设备列表
  // XPACK(A(devices, "xml:Device,sbs"));
  XPACK(A(devices, "xml:DeviceList,vl@Device"));
};

//设备列表信息
template <typename T>
struct DeviceListInfo {
  std::string SUID;        // SU编码
  std::vector<T> devices;  // 设备列表
  XPACK(O(SUID), A(devices, "xml:DeviceList,vl@Device"));
};

/************************ 常用组合 ************************/

//设备及其测点ID列表
struct DeviceSignalIDs {
  std::string ID;                                //设备ID
  std::vector<TSignalMeasurementId> TSignalIDs;  //测点ID列表
  std::vector<std::string> GetSPIDS() const;
  XPACK(X(F(ATTR), ID), A(TSignalIDs, "xml:TSignalMeasurementId,sbs"));
};

//设备及其监控点值列表
struct DeviceTSemaphores {
  std::string ID;                       //设备ID
  std::vector<TSemaphore> TSemaphores;  //监控点值列表
  XPACK(X(F(ATTR), ID), A(TSemaphores, "xml:TSemaphore,sbs"));
};

/************************ 固定报文专用和组合 ************************/

//登录LOGIN
struct LoginInfo {
  std::string UserName;  // 用户名
  std::string PassWord;  // 口令（采用MD5进行加密）
  std::string SUID;      // SU编码
  std::string SUIP;      // SU的内网IP
  std::string SUMAC;     // SU的MAC地址
  std::string SUVER;     // SU版本号

  LoginInfo() = default;
  //用于调试报文构造
  LoginInfo(const nlohmann::json& args)
      : UserName(args["UserName"]),
        PassWord(args["PassWord"]),
        SUID(args["SUID"]),
        SUIP(args["SUIP"]),
        SUMAC(args["SUMAC"]),
        SUVER(args["SUVER"]) {}

  XPACK(O(UserName, PassWord, SUID, SUIP, SUMAC, SUVER));
};

struct TAlarmList {
  std::vector<TAlarm> TAlarmList;
  XPACK(A(TAlarmList, "xml:TAlarmList,vl@TAlarm"));
};

//告警上报SEND_ALARM
using UploadAlarmInfo = SimpleValuesInfo<TAlarmList>;
using UploadAlarmAckInfo = EmptyACKInfo;

//获取监控点数据GET_DATA
using GetDataInfo = DeviceListInfo<DeviceSignalIDs>;

//获取监控点数据回复GET_DATA_ACK
struct GetDataAckInfo : public CommonACKInfo<DeviceList<DeviceTSemaphores>>,
                        public IAllResourceContainer<SpotAttr, DeviceAttr>,
                        public ISpotsContainer<SpotAttr> {
  //直接实现加载部分测点的方法，以记录加载失败的测点
  bool LoadSpots(const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) final;
  bool LoadAll(const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) final;
};

//写监控点值SET_POINT
using SetPointInfo = SimpleValuesInfo<DeviceList<DeviceTSemaphores>>;

//写监控点结果列表
struct DeviceSetResults {
  std::string ID;                                 //设备ID
  std::vector<TSignalMeasurementId> SuccessList;  // 控制成功的SPID列表
  std::vector<TSignalMeasurementId> FailList;     // 控制失败的SPID列表
  XPACK(X(F(ATTR), ID),
        A(SuccessList, "xml:SuccessList,vl@TSignalMeasurementId", FailList, "xml:FailList,vl@TSignalMeasurementId"));
};

//写监控点值回复SET_POINT_ACK
using SetPointAckInfo = DeviceListACKInfo<DeviceSetResults>;

//获取监控点门限数据GET_THRESHOLD
using GetThresholdInfo = DeviceListInfo<DeviceSignalIDs>;

//获取监控点门限数据回复GET_THRESHOLD_ACK
struct DevicesTThreshold {
  std::string ID;
  std::vector<TThresholdInfo> TThreshold;
  XPACK(X(F(ATTR), ID), A(TThreshold, "xml:TThreshold,sbs"));
};
// using GetThresholdAckInfo = CommonACKInfo<DeviceList<DevicesTThreshold>>;
struct GetThresholdAckInfo : public CommonACKInfo<DeviceList<DevicesTThreshold>>,
                             public IAllResourceContainer<SpotAttr, DeviceAttr>,
                             public ISpotsContainer<SpotAttr> {
  bool LoadSpots(const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) final;
  bool LoadAll(const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) final;
};

//写监控点门限数据SET_THRESHOLD
using SetThresholdInfo = SimpleValuesInfo<DeviceList<DevicesTThreshold>>;

//写监控点门限数据回复SET_THRESHOLD_ACK
using SetThresholdAckInfo = DeviceListACKInfo<DeviceSetResults>;

//获取SU注册信息GET_LOGININFO
using GetLoginInfo = SUInfo;

struct GetLoginAckInfo {
  std::string UserName;  //用户名
  std::string PassWord;  //口令
  std::string SUID;      // SU ID号
  std::string SUIP;      // SU的内网IP
  std::string SUMAC;     // SU的MAC地址
  std::string SUVER;     // SU版本号
  std::string SiteID;    //所属站点编码
  std::string SiteName;  //设备所在的站点名称
  std::string RoomID;    // SU物理机房编码
  std::string RoomName;  //设备所在的机房名称
  EnumResult Result;     //成功/失败
  std::string FailureCause;  //获取SU注册信息失败的原因（厂家自定义）。当Result取值为1时，FailureCause取值为“NULL”。
  XPACK(O(UserName, PassWord, SUID, SUIP, SUMAC, SUVER, SiteID, SiteName, RoomID, RoomName, Result, FailureCause));
};

//获取SU的FTP信息
// GetFTPInfo用SUInfo
using GetFTPInfo = SUInfo;
struct GetFTPAckInfo {
  std::string SUID;          // SUID号
  std::string UserName;      //用户登录名
  std::string PassWord;      //密码
  EnumResult Result;         // 1:SUCCESS或 0:FAILURE
  std::string FailureCause;  //失败原因(厂家自定义)，当取值Result为1时，FailureCause取值为‘NULL’
  XPACK(O(SUID, UserName, PassWord, Result, FailureCause));
};

//设置SU的FTP信息
// SetFTPAckInfo用CommonACKInfo
struct SetFTPInfo {
  std::string SUID;      // SUID号
  std::string UserName;  //用户登录名
  std::string PassWord;  //密码
  XPACK(O(SUID, UserName, PassWord));
};
using SetFTPAckInfo = CommonACKInfo<>;

//时间同步TIME_CHECK
struct TimeCheckInfo {
  std::string SUID;  // SUID号
  TimeInfo Time;     //本机时间
  XPACK(O(SUID, Time));
};
using TimeCheckAckInfo = CommonACKInfo<>;

//获取SU状态信息
// GetSUStatusInfo用SUInfo
using GetSUStatusInfo = SUInfo;
struct GetSUStatusAckInfo {
  std::string SUID;          // SUID号
  TSUStatus tSUStatus;       // SU状态
  EnumResult Result;         // 1:SUCCESS或 0:FAILURE
  std::string FailureCause;  // 失败原因
  XPACK(O(SUID, Result, FailureCause), A(tSUStatus, "TSUStatus"));
};

//更新SU状态信息获取周期UPDATE_SUINFO_INTERVAL
struct UpdateSUIntervalInfo {
  std::string SUID;  // SU设备的ID号，当SC需向所有的SU发送更新状态获取周期请求时，SUID取值为’NULL‘
  short Interval;  // SU状态信息获取周期值，以秒(s)为单位
};
using UpdateSUIntervalAckInfo = CommonACKInfo<>;

// 重启SUSET_SUREBOOT
using SetSURebootInfo = SUInfo;
using SetSURebootAckInfo = CommonACKInfo<>;

//请求动环设备配置数据GET_DEV_CONF
struct GetDevConfInfo {
  std::string SUID;      // SUID号
  std::string DeviceID;  //动环设备表示号，本操作只限于单个设备配置数据的查询
  XPACK(O(SUID, DeviceID));
};
struct TDevConfList {
  std::vector<TDevConf> devices;
  XPACK(A(devices, "xml:Device,sbs"));
};

//获取设备配置数据回复GET_DEV_CONF_ACK
using GetDevConfAckInfo = CommonACKInfo<TDevConfList>;

//上报动环设备的配置数据SEND_DEV_CONF_DATA
struct SendDevConfDataInfo : public SimpleValuesInfo<TDevConfList>, public IAllResourceContainer<SpotAttr, DeviceAttr> {
  bool LoadAll(const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) final;
};

using SendDevConfDataAckInfo = CommonACKInfo<>;

//写动环设备的配置数据SET_DEV_CONF_DATA
using SetDevConfDataInfo = SimpleValuesInfo<TDevConfList>;
struct SetDevConfDataAckInfo {
  std::string SUID;                 // SUID号
  EnumResult Result;                // 1:SUCCESS或 0:FAILURE
  std::string FailureCause;         // 失败原因
  std::vector<IDInfo> SuccessList;  // n个成功设备ID的列表
  std::vector<IDInfo> FailList;     // n个失败设备的列表
  XPACK(O(SUID, Result, FailureCause), A(SuccessList, "xml:SuccessList,vl@Device", FailList, "xml:FailList,vl@Device"));
};

//查询监控点存储规则
using GetStorageRuleInfo = DeviceListInfo<DeviceSignalIDs>;
struct DevicesTStorage {
  std::string ID;
  std::vector<TStorageRuleInfo> TStorageRule;
  XPACK(X(F(ATTR), ID), A(TStorageRule, "xml:TStorageRule,sbs"));
};

struct GetStorageRuleAckInfo : public CommonACKInfo<DeviceList<DevicesTStorage>>,
                               public IAllResourceContainer<SpotAttr, DeviceAttr>,
                               public ISpotsContainer<SpotAttr> {
  bool LoadSpots(const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) final;
  bool LoadAll(const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) final;
};
//写监控点存储规则
using SetStorageRuleInfo = SimpleValuesInfo<DeviceList<DevicesTStorage>>;
using SetStorageRuleAckInfo = DeviceListACKInfo<DeviceSetResults>;

}  // namespace xboard
}  // namespace xbrother