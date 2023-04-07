#pragma once
#include <string>
namespace xbrother {
namespace xboard {
class BCommon {
  struct DateTime {
    int year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
  };

  struct CPUPacked {
    char name[20];
    unsigned int user;
    unsigned int nice;
    unsigned int system;
    unsigned int idle;
  };

  // FSU心跳信息
  struct FSURunInfo {
    float cpu;
    float mem;
    float disk;
    std::string localtime;
  };

  // FSU注册信息
  struct FUSRegisterInfo {
    std::string name;
    std::string pwd;
    std::string fsuId;
    std::string fsuIp;
    std::string fsuMac;
    std::string fsuVer;
    std::string siteId;
    std::string siteName;
    std::string roomId;
    std::string roomName;
  };

  //获取FSU心跳间隔时间
  struct UpdateInterval {
    unsigned int interval;
  };

  //信号辆枚举
  enum class EnumType {
    DO = 1,
    AO = 2,
    AI = 3,
    DI = 4,
  };

  //告警等级
  enum class EnumLevel {
    CRITICAL = 1,
    MAJOR = 2,
    MINOR = 3,
    HINT = 4
  };

  //告警标志
  enum class EnumFlag {
    BEGIN = 1,
    END = 2
  };

  //报文结果
  enum class EnumResult {
    FAILURE = 0,
    SUCCRSS = 1
  };

  //信号状态
  enum class EnumState {
    NOALARM = 0,
    INVALD = 1
  };

  struct TSignalMeasurementID {
    std::string ID;  //监控点ID
    int signalNum;   //同设备类型监控点顺序号
  };

  //信号数据存储规则
  struct TStorageRule {
    TSignalMeasurementID tsignalID;  //设备采集点标识
    EnumType type;                   //数据类型
    float absoluteVal;               //绝对值阈值
    float relatuveVal;               //百分比阈值
    float storageInterval;           //存储时间间隔（单位：分钟）
    std::string storageReftime;      //存储参考时间  YYYY-MM-DD hh:mm:ss
  };

  struct TAlarm {
    std::string serialNo;            //告警序号
    std::string nmAlarmID;           //网管告警编号（告警标准化编号）
    std::string deviceID;            //设备ID
    TSignalMeasurementID tsignalID;  //设备采集点标识
    std::string alarmTime;           //告警时间
    EnumLevel alarmLevel;            //告警等级
    EnumFlag alarmFlag;              //告警标志
    std::string alarmDesc;           //告警描述
    float eventValue;                //告警触发值
    std::string alarmRemark;         //预留字段
  };

  struct TSignal {
    TSignalMeasurementID tsignalID;  //设备采集点标识
    std::string signalName;          //信号名称
    EnumType type;                   //数据类型
    float threshold;                 //门限制
    EnumLevel alarmLevel;            //告警等级
    std::string nmAlarmID;           //网管告警编号
  };

  struct TDevConf {
    std::string deviceID;          //设备ID
    std::string deviceName;        //设备名称
    std::string siteName;          //所属站点名称
    std::string siteID;            //所属站点编号
    std::string roomID;            // FSU物理机房编号
    std::string roomName;          //设备所在机房名称
    std::string deviceType;        //设备类型（按动环标准化定义）
    std::string deviceSubType;     //设备子类型（按动环标准化定义）
    std::string model;             //设备型号
    std::string brand;             //设备品牌
    float ratedCapacity;           //额定；容量
    std::string version;           //版本
    std::string beginRunTime;      //启动时间
    std::string devDesc;           //设备信息描述
    std::vector<TSignal> signals;  //一个或多个监控点信息
    std::string confRemark;        //预留字段
  };

 public:
  BCommon();
  ~BCommon();

  int GetSysteamInfo(FSURunInfo &fsuInfo);                   //获取状态信息
  int Reboot();                                              //重启
  int SynClock(const DateTime &inTime);                      //时钟同步
  float GetCpuUsageRatio();                                  //获取CPU使用率
  float GetMemoryUsageRatio();                               //获取内存使用率
  float GetMemoryUsageRatio1();                              //获取内存使用率
  float GetDiskUsageRatio();                                 //获取磁盘占用率
  std::string GetLocalTime();                                //获取本地时间
  int GetRegisterInfo(FUSRegisterInfo &registerInfo);        //获取注册FSU信息
  int SetRegisterInfo(const FUSRegisterInfo &registerInfo);  //设置注册FSU信息
  int GetUpdateInterval(UpdateInterval &interval);           //获取心跳时间间隔
  int SetUpdateInterval(const UpdateInterval &interval);     //设置心跳时间间隔

 private:
  void GetCPUoccupy(CPUPacked &cpust);
  float CalCPUoccupy(const CPUPacked &first, const CPUPacked &second);

  const std::string m_registerPath = "/home/xbrother/bnorth_config/register_config.json";
  const std::string m_intervalPath = "/home/xbrother/bnorth_config/update_interval.json";
};

}  // namespace xboard
}  // namespace xbrother