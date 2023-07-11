
/*
PS：
 1报文参数结构体定义;所有直接交互的参数结构体务必与Info为同一节点
 2如果值类型不为string，序列化时必定生成一个非空值，除非设置默认值时不生成相应的Key信息
 */
#pragma once
#include <nlohmann/json.hpp>

#include "HNEP_enum.h"
#include "third_party/xpack-1.0.2/xml.h"

namespace xbrother {
namespace xboard {

/************************ 基础类型 ************************/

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
  std::string ID;      //监控点ID
  short SignalNumber;  //同设备同类监控点顺序号
  XPACK(O(ID, SignalNumber));
}

//信号量的值的结构
struct TSemaphore {
  std::string ID;           // 监控点ID
  std::string MeasuredVal;  // 实测值。该字段对所有类型的信号数据均有效；当出现在SC->FSU操作中时，该字段置为“NULL”
  std::string SetupVal;  // 设置值。该字段只适用于遥调和遥控信号，并且只在SC->FSU操作中有效，其余情况下置为“NULL”
  std::string Time;      // 时间，格式YYYY-MM-DD<SPACE键>hh:mm:ss（采用24小时的时间制式）
  short SignalNumber;    // 同设备同类监控点顺序号
  EnumType Type;         // 数据类型
  EnumState Status;      // 状态
  XPACK(X(F(ATTR), Type, ID, SignalNumber, MeasuredVal, SetupVal, Status, Time));
};

//信号量的门限值的结构
struct TThreshold {
  std::string ID;         // 监控点ID
  std::string NMAlarmID;  // 网管告警编号（告警标准化编号）
  float Threshold;        // 告警门限值
  short SignalNumber;     // 同设备同类监控点顺序号
  EnumType Type;          // 数据类型
  EnumLevel AlarmLevel;   // 告警等级
  XPACK(X(F(ATTR), Type, ID, SignalNumber, Threshold, AlarmLevel, NMAlarmID));
};

struct TStorageRule {
  std::string ID;              //监控点ID
  float AbsoluteVal;           //绝对阀值注3
  float RelativeVal;           //百分比阀值注3
  long StorageInterval;        //存储时间间隔（单位：分钟）
  short SignalNumber;          //同设备同类监控点顺序号
  EnumType Type;               //数据类型
  std::string StorageRefTime;  //存储参考时间，格式YYYY-MM-DD<SPACE键>hh:mm:ss（采用24小时的时间制式）
  XPACK(X(F(ATTR), Type, ID, SignalNumber, AbsoluteVal, RelativeVal, StorageInterval, StorageRefTime));
};

//告警消息的结构
struct TAlarm {
  std::string ID;           //监控点ID，对于非监控点越限类告警，该参数取值为“NULL”
  std::string SerialNo;     //告警序号
  std::string NMAlarmID;    //网管告警编号（告警标准化编号）
  std::string DeviceID;     //设备ID
  std::string AlarmTime;    //告警时间，YYYY-MM-DD<SPACE键>hh:mm:ss（采用24小时的时间制式）
  std::string AlarmDesc;    //告警的事件描述
  std::string AlarmRemark;  //预留字段
  float EventValue;         //告警触发值。对于非监控点越限类告警，该字段置空。
  short SignalNumber;  //同设备同类监控点顺序号，对于非监控点越限类告警，该参数取值为“NULL”
  EnumLevel AlarmLevel;  //告警级别
  EnumFlag AlarmFlag;    //告警标志
  XPACK(X(F(ATTR), SerialNo, NMAlarmID, DeviceID, ID, SignalNumber, AlarmTime, AlarmLevel, AlarmFlag, AlarmDesc,
          EventValue, AlarmRemark));
};

// FSU状态参数
struct TSUStatus {
  float CPUUsage;       // CPU使用率
  float MEMUsage;       //内存使用率
  float HardDiskUsage;  // FSU硬盘占用率（含SD卡等存储介质）
  XPACK(O(CPUUsage, MEMUsage, HardDiskUsage));
};

//监控点信号配置信息
struct TSignal {
  std::string SignalName;  //信号名称
  std::string ID;          //监控点ID
  short SignalNumber;  //同设备同类监控点顺序号，对于非监控点越限类告警，该参数取值为“NULL”
  float Threshold;        //门限值
  EnumType Type;          //数据类型
  EnumLevel AlarmLevel;   //告警级别
  std::string NMAlarmID;  //网管告警编号
  XPACK(O(ID, SignalNumber, SignalName, Type, Threshold, AlarmLevel, NMAlarmID));
};

struct TSignalList {
  int Count;
  std::vector<TSignal> Signals;  //监控点信号配置列表
  XPACK(X(F(ATTR), Count), A(Signals, "xml:Signal,sbs"));
}

//监控对象配置信息
struct TDevConf {
  std::string DeviceID;       //设备ID
  std::string DeviceName;     //设备名称
  std::string SiteID;         //所属站点编码
  std::string RoomID;         // FSU物理机房编码
  std::string SiteName;       //设备所在的站点名称
  std::string RoomName;       //设备所在的机房名称
  std::string DeviceType;     //设备类型（按动环标准化定义）
  std::string DeviceSubType;  //设备子类型（按动环标准化定义）
  std::string Model Char;     //设备型号
  std::string Brand Char;     //设备品牌
  float RatedCapacity;        //额定容量
  std::string Version;        //版本
  std::string BeginRunTime;   //启用时间
  std::string DevDescribe;    //设备描述信息（包含设备的安装位置）
  std::string ConfRemark;     //配置预留字段
  TSignalList Signals;        //监控点信号配置信息
  XPACK(X(F(ATTR), DeviceID, , DeviceName, SiteID, RoomID, SiteName, RoomName, DeviceType, DeviceSubType, Model, Brand,
          RatedCapacity, Version, BeginRunTime, DevDescribe, ConfRemark),
        O(Signals));
};

/************************ 通用 ************************/

//通用回复值报文
template <typename T = void>
struct CommonACKInfo {
  std::string SUID;          // FSU编码
  std::string Result;        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;   //失败错误码，有限枚举
  std::string FailureCause;  // 失败原因
  T Values;                  //值列表
  XPACK(O(SUID, Result, FailureCode, FailureCause, Values));
};

//空值回复特化
template <>
struct CommonACKInfo<void> {
  std::string SUID;          // FSU编码
  std::string Result;        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;   //失败错误码，有限枚举
  std::string FailureCause;  // 失败原因
  XPACK(O(SUID, Result, FailureCode, FailureCause));
};

//设备列表
template <typename T>
struct DeviceList {
  std::vector<T> devices;
  XPACK(A(devices, "xml:DeviceList,vl@Device"));
};

/************************ 组合 ************************/

//设备及其SID列表
struct DeviceSPIDs {
  std::string ID;                  //设备ID
  std::vector<std::string> SPIDs;  // SPID列表
  XPACK(X(F(ATTR), ID), A(SPIDs, "xml:SPID,sbs"));
};

//设备控制结果列表
struct DeviceCotrlSPIDs {
  std::string ID;                        //设备ID
  std::vector<std::string> SuccessList;  // 控制成功的SPID列表
  std::vector<std::string> FailList;     // 控制失败的SPID列表
  XPACK(X(F(ATTR), ID), A(SuccessList, "xml:SuccessList,vl@SPID", FailList, "xml:FailList,vl@SPID"));
};

//设备及其监控点值列表
struct DeviceTSemaphores {
  std::string ID;                       //设备ID
  std::vector<TSemaphore> TSemaphores;  //监控点值列表
  XPACK(X(F(ATTR), ID), A(TSemaphores, "xml:TSemaphore,sbs"));
};

/************************ 具体业务请求 ************************/

struct SUIDInfo {
  std::string SUID;  // FSU编码
  SUIDInfo() = default;
  //用于调试报文构造
  SUIDInfo(const nlohmann::json& args) : SUID(args["SUID"]) {}
  XPACK(O(SUID));
};

struct LoginInfo {
  std::string UserName;   // SC注册机认证用用户名
  std::string Password;   // SC注册机认证用口令
  std::string SUID;       // FSU编码
  std::string SUIP;       //分配给FSU的IP地址
  std::string SUPort;     // FSU WebService 的端口号
  std::string SUVendor;   // FSU的制造商名称
  std::string SUModel;    // FSU的型号
  std::string SUHardVer;  // FSU的硬件版本号
  std::string SUSoftVer;  // FSU的软件版本号
  LoginInfo() = default;
  //用于调试报文构造
  LoginInfo(const nlohmann::json& args)
      : UserName(args["UserName"]),
        Password(args["Password"]),
        SUID(args["SUID"]),
        SUIP(args["SUIP"]),
        SUPort(args["SUPort"]),
        SUVendor(args["SUVendor"]),
        SUModel(args["SUModel"]),
        SUHardVer(args["SUHardVer"]),
        SUSoftVer(args["SUSoftVer"]) {}
  XPACK(O(UserName, Password, SUID, SUIP, SUPort, SUVendor, SUModel, SUHardVer, SUSoftVer));
};

struct LoginACKInfo {
  std::string SUID;              // FSU编码
  std::string SCIP;              //分配给FSU的IP地址
  std::string SCPort;            // SC采集机WebService的端口号
  std::string Result;            // SUCCESS或FAILURE
  std::string FailureCode;       //
  std::string FailureCause;      // 失败原因
  std::vector<std::string> ACL;  //白名单
  XPACK(O(SUID, SCIP, SCPort, Result, FailureCode, FailureCause), A(ACL, "xml:ACL,vl@WhiteIP"));
};

struct SetSCIPInfo {
  std::string SUID;              // FSU编码
  std::string SCIP;              // SC采集机IP
  std::string SCPort;            // SC采集机端口
  std::string SCLoginIP;         // SC注册机IP
  std::string SCLoginPort;       // SC注册机端口
  std::vector<std::string> ACL;  // 白名单
  XPACK(O(SUID, SCIP, SCPort, SCLoginIP, SCLoginPort), A(ACL, "xml:ACL,vl@WhiteIP"));
};

struct GetDataInfo {
  std::string SUID;                     // FSU编码
  std::vector<DeviceSPIDs> DeviceList;  //广义设备ID列表
  XPACK(O(SUID), A(DeviceList, "xml:DeviceList,vl@Device"));
};

//控制命令参数
struct SetRMCtrlCmdInfo {
  std::string SUID;                      // FSU编码
  DeviceList<DeviceTSemaphores> Values;  //下发的测点值列表
  XPACK(O(SUID, Values));
};

//控制结果响应
struct SetRMCtrlCmdACKInfo {
  std::string SUID;                          // FSU编码
  std::string Result;                        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;                   //失败错误码，有限枚举
  std::string FailureCause;                  // 失败原因
  std::vector<DeviceCotrlSPIDs> deviceList;  //控制结果
  XPACK(O(SUID, Result, FailureCode, FailureCause), A(deviceList, "xml:DeviceList,vl@Device"));
};

struct StatusACKInfo {
  std::string SUID;          // FSU编码
  std::string Result;        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;   //失败错误码，有限枚举
  std::string FailureCause;  // 失败原因
  TSUStatus Status;          //状态值
  XPACK(O(SUID, Result, FailureCode, FailureCause, Status));
};

struct SUIDACKInfo {
  std::string SUID;          // FSU编码
  std::string Result;        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;   //失败错误码，有限枚举
  std::string FailureCause;  // 失败原因
  XPACK(O(SUID, Result, FailureCode, FailureCause));
};

struct SetTimeInfo {
  std::string SUID;
  TimeInfo Time;
  XPACK(O(SUID, Time));
};

struct FTPACKInfo {
  std::string SUID;
  std::string UserName;
  std::string Password;
  std::string FTPPort;
  std::string Result;        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;   //失败错误码，有限枚举
  std::string FailureCause;  // 失败原因
  XPACK(O(SUID, UserName, Password, FTPPort, Result, FailureCode, FailureCause));
};

struct SetFTPInfo {
  std::string SUID;
  std::string UserName;
  std::string Password;
  std::string FTPPort;
  XPACK(O(SUID, UserName, Password, FTPPort));
};

struct TAlarmInfo {
  std::string SerialNo;
  std::string SUID;
  std::string DeviceID;
  std::string SPID;
  std::string StartTime;
  std::string EndTime;
  float TriggerVal;
  EnumAlarmLevel AlarmLevel;
  EnumFlag AlarmFlag;
  std::string AlarmDesc;
  std::string AlarmFriDesc;

  XPACK(O(SerialNo, SUID, DeviceID, SPID, StartTime, EndTime, TriggerVal, AlarmLevel, AlarmFlag, AlarmDesc,
          AlarmFriDesc));
};

struct TAlarmList {
  std::vector<TAlarmInfo> TAlarmList;

  XPACK(A(TAlarmList, "xml:TAlarmList,vl@TAlarm"));
};

template <typename T>
struct CommonAlarmInfo {
  T Values;
  XPACK(O(Values));
};

struct UploadAlarmACKInfo {
  std::string SUID;
  std::string Result;        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;   //失败错误码，有限枚举
  std::string FailureCause;  // 失败原因
  std::string SCSerialNo;
  std::vector<std::string> FailureSerialNo;

  XPACK(O(SUID, Result, FailureCode, FailureCause, SCSerialNo),
        A(FailureSerialNo, "xml:FailureSerialNoList,vl@FailureList"));
};

struct GetAlarmACKInfo {
  std::string Result;        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;   //失败错误码，有限枚举
  std::string FailureCause;  // 失败原因
  std::vector<TAlarmInfo> Values;

  XPACK(O(Result, FailureCode, FailureCause), A(Values, "xml:Values,vl@Values"));
};

struct SPConfigOptionInfo {
  EnumType Type;              //监控点种类
  std::string SPID;           //监控点ID
  EnumConfigOption OptionID;  //配置方案选项
  XPACK(X(F(ATTR), Type, SPID, OptionID));
};
struct DeviceConfigOptionInfo {
  std::string ID;
  std::vector<SPConfigOptionInfo> TConfigOption;
  XPACK(X(F(ATTR), ID), A(TConfigOption, "xml:TConfigOption,sbs"));
};

struct SetConfigOptionInfo {
  std::string SUID;                           // SUID
  DeviceList<DeviceConfigOptionInfo> Values;  //设备列表
  XPACK(O(SUID, Values));
};

struct SetConfigOptionResult {
  std::string ID;                        //设备ID
  std::vector<std::string> SuccessList;  // 成功的SPID列表
  std::vector<std::string> FailList;     // 失败的SPID列表
  XPACK(X(F(ATTR), ID), A(SuccessList, "xml:SuccessList,vl@SPID", FailList, "xml:FailList,vl@SPID"));
};

struct SetConfigOptionACKInfo {
  std::string SUID;
  std::string Result;        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;   //失败错误码，有限枚举
  std::string FailureCause;  // 失败原因
  std::vector<SetConfigOptionResult> DeviceList;
  XPACK(O(SUID, Result, FailureCode, FailureCause), A(DeviceList, "xml:DeviceList,vl@Device"));
};

struct FileListInfo {
  std::string FileName;
  XPACK(X(F(ATTR), FileName));
};

struct FilListInfo {
  std::vector<FileListInfo> ConfigList;
  XPACK(A(ConfigList, "xml:ConfigList,sbs"));
};

struct GetFactoryConfigACKInfo {
  std::string SUID;          // FSU编码
  std::string Result;        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;   //失败错误码，有限枚举
  std::string FailureCause;  // 失败原因
  FilListInfo FileList;
  XPACK(O(SUID, Result, FailureCode, FailureCause, FileList));
};

struct FactoryConfigInfo {
  std::string SUID;  // FSU编码
  FilListInfo FileList;
  XPACK(O(SUID, FileList));

  FactoryConfigInfo() = default;

  FactoryConfigInfo(const nlohmann::json& args) {
    SUID = args["SUID"];
    FileList.ConfigList.push_back({args["FileName"]});
  }
};

struct FilListACKInfo {
  FilListInfo SuccessFileList;
  FilListInfo FailFileList;
  XPACK(O(SuccessFileList, FailFileList));
};
struct SetFactoryConfigACKInfo {
  std::string SUID;          // FSU编码
  std::string Result;        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;   //失败错误码，有限枚举
  std::string FailureCause;  // 失败原因
  FilListACKInfo FileList;
  XPACK(O(SUID, FileList));
};

}  // namespace xboard
}  // namespace xbrother