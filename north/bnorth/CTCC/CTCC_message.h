
/*
PS：
 1报文参数结构体定义;所有直接交互的参数结构体务必与Info为同一节点
 2如果值类型不为string，序列化时必定生成一个非空值，除非设置默认值时不生成相应的Key信息
 */
#pragma once
#include <nlohmann/json.hpp>

#include "CTCC_define.h"
#include "ctcc_dac/ctcc_dac_define.h"
#include "resource/resource_container.h"
#include "third_party/xpack-1.0.2/xml.h"

namespace xbrother {
namespace xboard {

/************************ 基础类型 ************************/

struct SUIDInfo {
  std::string SUID;  // FSU编码
  SUIDInfo() = default;
  //用于调试报文构造
  SUIDInfo(const nlohmann::json& args) : SUID(args["SUID"]) {}
  XPACK(O(SUID));
};

struct TSemaphore : public ISpotContainer<SpotAttr> {
  EnumType Type;            // 数据类型
  std::string SPID;         // 监控点ID
  std::string MeasuredVal;  // 实测值/控制值(不能使用float,因为可能为空)
  std::string Meanings;     // 遥信、遥控、遥调信号意义，遥测、阈值信号忽略本项(忽略时为空)
  std::string ReportTime;   // 实时数据时间，YYYY-MM-DD<SPACE键>hh:mm:ss（采用24小时的时间制式）
  EnumState Status;         // 状态

  bool LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) final;

  XPACK(X(F(ATTR), Type, SPID, MeasuredVal, Meanings, ReportTime, Status));
};

struct strTSUStatus {
  std::string CPUUsage;
  std::string MEMUsage;
  std::string SUDateTime;
  XPACK(O(CPUUsage, MEMUsage, SUDateTime));
};

struct TimeInfo {
  int Year;
  int Month;
  int Day;
  int Hour;
  int Minute;
  int Second;
  XPACK(O(Year, Month, Day, Hour, Minute, Second));
};

struct TAlarmInfo {
  std::string localID;  //本地用于标识的ID，不是报文的组成部分
  std::string SerialNo;
  std::string SUID;
  std::string DeviceID;
  std::string SPID;
  std::string StartTime;
  std::string EndTime;
  float TriggerVal;
  // EnumAlarmLevel AlarmLevel;
  // EnumFlag AlarmFlag;
  std::string AlarmLevel;
  std::string AlarmFlag;
  std::string AlarmDesc;
  std::string AlarmFriDesc;

  TAlarmInfo() = default;
  //用于调试报文构造
  TAlarmInfo(const nlohmann::json& args)
      : SerialNo(args["SerialNo"]),
        SUID(args["SUID"]),
        DeviceID(args["DeviceID"]),
        SPID(args["SPID"]),
        StartTime(args["StartTime"]),
        EndTime(args["EndTime"]),
        TriggerVal(atof(args["TriggerVal"].get<std::string>().c_str())),
        // AlarmLevel(EnumAlarmLevel(args["AlarmLevel"].get<int>())),
        // AlarmFlag(EnumFlag(args["AlarmFlag"].get<int>())),
        AlarmLevel(args["AlarmLevel"]),
        AlarmFlag(args["AlarmFlag"]),
        AlarmDesc(args["AlarmDesc"]),
        AlarmFriDesc(args["AlarmFriDesc"]) {}

  XPACK(O(SerialNo, SUID, DeviceID, SPID, StartTime, EndTime, TriggerVal, AlarmLevel, AlarmFlag, AlarmDesc,
          AlarmFriDesc));
};

struct FileListInfo {
  std::string FileName;
  XPACK(X(F(ATTR), FileName));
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

template <typename T>
struct SingleValueInfo {
  T Values;
  XPACK(O(Values));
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

//设备和测点结果列表
struct DeviceSPIDsResult {
  std::string ID;                        //设备ID
  std::vector<std::string> SuccessList;  // 成功的SPID列表
  std::vector<std::string> FailList;     // 失败的SPID列表
  XPACK(X(F(ATTR), ID), A(SuccessList, "xml:SuccessList,vl@SPID", FailList, "xml:FailList,vl@SPID"));
};

//设备及其监控点值列表
struct DeviceTSemaphores : public ISpotsContainer<SpotAttr> {
  std::string ID;                       //设备ID
  std::vector<TSemaphore> TSemaphores;  //监控点值列表

  bool LoadSpots(const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) final;

  XPACK(X(F(ATTR), ID), A(TSemaphores, "xml:TSemaphore,sbs"));
};

struct TAlarmList {
  std::vector<TAlarmInfo> TAlarmList;
  XPACK(A(TAlarmList, "xml:TAlarmList,vl@TAlarm"));
};

/************************ 具体业务请求 ************************/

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

struct GetDataAckInfo : public CommonACKInfo<DeviceList<DeviceTSemaphores>>,
                        public IAllResourceContainer<SpotAttr, DeviceAttr>,
                        public ISpotsContainer<SpotAttr> {
  //直接实现加载部分测点的方法，以记录加载失败的测点
  bool LoadSpots(const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) final;
  bool LoadAll(const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) final;
};

//控制命令参数
struct SetRMCtrlCmdInfo {
  std::string SUID;                      // FSU编码
  DeviceList<DeviceTSemaphores> Values;  //下发的测点值列表
  XPACK(O(SUID, Values));
};

//控制结果响应
struct SetRMCtrlCmdACKInfo {
  std::string SUID;                           // FSU编码
  std::string Result;                         // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;                    //失败错误码，有限枚举
  std::string FailureCause;                   // 失败原因
  std::vector<DeviceSPIDsResult> deviceList;  //控制结果
  XPACK(O(SUID, Result, FailureCode, FailureCause), A(deviceList, "xml:DeviceList,vl@Device"));
};

struct StatusACKInfo {
  std::string SUID;          // FSU编码
  std::string Result;        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;   //失败错误码，有限枚举
  std::string FailureCause;  // 失败原因
  strTSUStatus TSUStatus;    //状态值
  XPACK(O(SUID, Result, FailureCode, FailureCause, TSUStatus));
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

struct SPConfigOptionInfo : public ISpotContainer<SpotAttr> {
  EnumType Type;              //监控点种类
  std::string SPID;           //监控点ID
  EnumConfigOption OptionID;  //配置方案选项

  bool LoadSpot(const SpotProxy<SpotResource<SpotAttr>>& spotNode) final;

  XPACK(X(F(ATTR), Type, SPID, OptionID));
};

// <Response TimeStamp="2023-08-28 16:05:28" Sign="A9549A5A38035CC45E6589A5E45E582041BCE10B8296A83F06ACEAD651B46921">
//   <PK_Type>
//     <Name>GET_SPCONFIGOPTION_ACK</Name>
//     <Code>402</Code>
//   </PK_Type>
//   <Info>
//     <SUID>CTZJ0123456</SUID>
//     <Result>SUCCESS</Result>
//     <FailureCode />
//     <FailureCause />
//     <Values>
//       <DeviceList>
//         <Device ID="2010001">
//           <TConfigOption Type="2" SPID="12345" OptionID="0" />
//           <TConfigOption Type="2" SPID="12346" OptionID="0" />
//           <TConfigOption Type="2" SPID="12347" OptionID="0" />
//           <TConfigOption Type="2" SPID="12348" OptionID="0" />
//           <TConfigOption Type="4" SPID="12349" OptionID="0" />
//           <TConfigOption Type="4" SPID="12350" OptionID="0" />
//           <TConfigOption Type="4" SPID="12351" OptionID="0" />
//           <TConfigOption Type="2" SPID="12352" OptionID="0" />
//           <TConfigOption Type="4" SPID="12353" OptionID="0" />
//         </Device>
//       </DeviceList>
//     </Values>
//   </Info>
// </Response>
struct DeviceConfigOptionInfo {
  std::string ID;
  std::vector<SPConfigOptionInfo> TConfigOption;
  XPACK(X(F(ATTR), ID), A(TConfigOption, "xml:TConfigOption,sbs"));
};

struct GetConfigOptionACKInfo : public CommonACKInfo<DeviceList<DeviceConfigOptionInfo>>,
                                public IAllResourceContainer<SpotAttr, DeviceAttr>,
                                public ISpotsContainer<SpotAttr> {
  bool LoadSpots(const std::unordered_map<std::string, SpotProxy<SpotResource<SpotAttr>>>& spotNodes) final;
  bool LoadAll(const std::unordered_map<std::string, DeviceProxy<SpotResource<SpotAttr>, DeviceAttr>>& nodes) final;
};

struct SetConfigOptionInfo {
  std::string SUID;                           // SUID
  DeviceList<DeviceConfigOptionInfo> Values;  //设备列表
  XPACK(O(SUID, Values));
};

struct SetConfigOptionACKInfo {
  std::string SUID;
  std::string Result;        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;   //失败错误码，有限枚举
  std::string FailureCause;  // 失败原因
  std::vector<DeviceSPIDsResult> DeviceList;
  XPACK(O(SUID, Result, FailureCode, FailureCause), A(DeviceList, "xml:DeviceList,vl@Device"));
};

struct FilListInfo {
  std::vector<FileListInfo> ConfigFile;
  XPACK(A(ConfigFile, "xml:ConfigFile,sbs"));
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

  FactoryConfigInfo(const nlohmann::json& args) : SUID(args["SUID"]) {
    FileList.ConfigFile.push_back({args["FileName"]});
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
  XPACK(O(SUID, Result, FailureCode, FailureCause, FileList));
};

//获取门禁的配置数据和回复
using GetSmartDoorInfo = SUIDInfo;

struct SmartDoorDevice {
  std::string ID;                     //门禁控制器设备ID
  int DoorMaxNo;                      //
  std::vector<SDoor> SmartDoorValue;  //门配置
  XPACK(X(F(ATTR), ID, DoorMaxNo), A(SmartDoorValue, "xml:SmartDoorValue,sbs"));
};

using GetSmartDoorAckInfo = CommonACKInfo<DeviceList<SmartDoorDevice>>;

struct SmartCardDevice {
  std::string ID;                        //智能门禁控制设备编码
  std::vector<SCardAuth> SDoorAuthData;  //智能门禁设备遥控、授权命令列表
  XPACK(X(F(ATTR), ID), A(SDoorAuthData, "xml:SDoorAuthData,sbs"));
};

struct SetSmartDoorInfo {
  std::string SUID;        // FSU编码
  std::string ActionType;  //动作类型
  long ActionID;           //遥控、授权命令序号
  SmartCardDevice Device;
  XPACK(O(SUID, ActionType, ActionID, Device));
};

struct CommSmartDoorSetInfo {
  std::string SUID;          // FSU编码
  long ActionID;             //遥控、授权命令序号
  std::string DeviceID;      //智能门禁控制器设备编码
  std::string Result;        // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;   //失败错误码，有限枚举
  std::string FailureCause;  // 失败原因

  CommSmartDoorSetInfo() = default;
  CommSmartDoorSetInfo(const nlohmann::json& args)
      : SUID(args["SUID"]),
        ActionID(args["ActionID"]),
        DeviceID(args["DeviceID"]),
        Result(args["Result"]),
        FailureCode(args["FailureCode"]),
        FailureCause(args["FailureCause"]) {}
  XPACK(O(SUID, ActionID, DeviceID, Result, FailureCode, FailureCause));
};

using SetSmartDoorAckInfo = CommSmartDoorSetInfo;

//主动发送门禁授权设置结果请求和回复
using SendSmartDoorInfo = CommSmartDoorSetInfo;

struct SendSmartDoorAckInfo {
  std::string SUID;    // FSU编码
  long ActionID;       //遥控、授权命令序号
  std::string Result;  // 1:SUCCESS或 0:FAILURE
  XPACK(O(SUID, ActionID, Result));
};

struct SendDoorEventInfo {
  std::string SUID;                        // FUS编码
  std::vector<SDoorEvent> SDoorEventList;  //智能门禁事件列表

  SendDoorEventInfo() = default;
  SendDoorEventInfo(const nlohmann::json& args) : SUID(args["SUID"]) {}

  XPACK(O(SUID), A(SDoorEventList, "xml:SDoorEventList,vl@SDoorEvent"));
};

struct SendDoorEventAckInfo {
  std::string SUID;                              // FSU编码
  std::string Result;                            // 1:SUCCESS或 0:FAILURE
  std::string FailureCode;                       //失败错误码，有限枚举
  std::string FailureCause;                      // 失败原因
  std::vector<std::string> FailureSerialNoList;  //未成功接收的事件信息的告警序号列表
  XPACK(O(SUID, Result, FailureCode, FailureCause),
        A(FailureSerialNoList, "xml:FailureSerialNoList,vl@FailureSerialNo"));
};

struct GetSmartDoorUserInfo {
  std::string SUID;      // FSU编码
  long ActionID;         //遥控、授权命令序号
  std::string DeviceID;  // 智能门禁控制器设备编码
  XPACK(O(SUID, ActionID, DeviceID));
};

using GetSmartDoorUserAckInfo = CommSmartDoorSetInfo;

struct SendSmartDoorUserInfo {
  std::string SUID;      // FSU编码
  std::string DeviceID;  //智能门禁控制设备编码
  long ActionID;         //遥控、授权命令序号
  long EndNumber;        //本报返回的最大用户卡序号
  short IsComplete;      //本包已上报所有用户时为1，否则为0
  std::vector<SCardAuth> SDoorAuthDataList;

  SendSmartDoorUserInfo() = default;
  SendSmartDoorUserInfo(const nlohmann::json& args)
      : SUID(args["SUID"]),
        DeviceID(args["DeviceID"]),
        ActionID(args["ActionID"]),
        EndNumber(args["EndNumber"]),
        IsComplete(args["IsComplete"]) {}

  XPACK(O(SUID, DeviceID, ActionID, EndNumber, IsComplete),
        A(SDoorAuthDataList, "xml:SDoorAuthDataList,vl@SDoorAuthData"));
};

struct SendSmartDoorUserAckInfo {
  std::string SUID;      // FSU编码
  std::string DeviceID;  //智能门禁控制设备编码
  long ActionID;         //遥控、授权命令序号
  long EndNumber;        //本报返回的最大用户卡序号
  short IsComplete;      //本包已上报所有用户时为1，否则为0
  std::string Result;
  XPACK(O(SUID, DeviceID, ActionID, EndNumber, IsComplete, Result));
};

}  // namespace xboard
}  // namespace xbrother