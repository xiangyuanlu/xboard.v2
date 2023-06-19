#pragma once

#include <unordered_map>

namespace xbrother {
namespace xboard {

class EnumResult {
 public:
  constexpr static const char *FAILURE = "FAILURE";
  constexpr static const char *SUCCESS = "SUCCESS";

  //正常情况下会使用字符串,不排除使用数字的情况

  constexpr static const char *FAILURE_CODE = "0";
  constexpr static const char *SUCCESS_CODE = "1";
};

class EnmuFailure {
 public:
  constexpr static const char *USERNAME_ERROR = "USERNAME_ERROR";          //	用户名错
  constexpr static const char *PASSWORD_ERROR = "PASSWORD_ERROR";          //	密码错
  constexpr static const char *SUID_ERROR = "SUID_ERROR";                  //	错误的SUID
  constexpr static const char *DEVICEID_ERROR = "DEVICEID_ERROR";          //	错误的广义设备ID
  constexpr static const char *SPID_ERROR = "SPID_ERROR";                  //	错误的SPID
  constexpr static const char *IP_ERROR = "IP_ERROR";                      //	IP错误
  constexpr static const char *NOFILE_ERROR = "NOFILE_ERROR";              //	没有文件
  constexpr static const char *CONFIG_CHECK_ERROR = "CONFIG_CHECK_ERROR";  //	配置验证失败
  constexpr static const char *CONFIG_ERROR = "CONFIG_ERROR";              //	配置方案选项值超出范围
  constexpr static const char *DATA_FORMAT_ERROR = "DATA_FORMAT_ERROR";    //	数据格式错
  constexpr static const char *CTRL_TIMEOUT = "CTRL_TIMEOUT";              //	控制超时
  constexpr static const char *CTRL_PARA_ERROR = "CTRL_PARA_ERROR";        //	控制参数错
  constexpr static const char *IP_OUTOFACL_ERROR = "IP_OUTOFACL_ERROR";    //	IP不在ACL范围
  constexpr static const char *NOFILEDIR_ERROR = "NOFILEDIR_ERROR";        //	文件目录不存在

  constexpr static const char *AlarmTime_NULL = "AlarmTime_NULL";  //	告警开始时间为空或者告警开始时间的年份错误
  constexpr static const char *AlarmTrigger_NULL = "AlarmTrigger_NULL";  //	告警触发值为空
  constexpr static const char *AlarmLevel_NULL = "AlarmLevel_NULL";      //	告警级别为空或者不规范
  constexpr static const char *AlarmFlag_NULL = "AlarmFlag_NULL";        //	告警标识为空或不规范
  //	一条报文包含超过约定数量的告警信息或者报文中的告警信息为空
  constexpr static const char *AlarmNum_ERROR = "AlarmNum_ERROR";
  //	告警序号为空或者其长度不等于10位数字或者大于4294967295（此数据为十进制整数的最大值，若大于会溢出）
  constexpr static const char *AlarmSN_ERROR = "AlarmSN_ERROR";
  constexpr static const char *Alarm_ERROR = "Alarm_ERROR";  //	告警标识为END，但告警结束时间为空
  constexpr static const char *Alarm_Sending_Failed = "Alarm_Sending_Failed";  //	FSU向SC发送告警失败
  constexpr static const char *Alarm_Failed = "Alarm_Failed";                  // SU存在发送失败的告警
  constexpr static const char *OTHER_ERROR = "OTHER_ERROR";                    //其他错误
};

//监控点种类
enum class EnumType {
  TI = 1,  //	阈值生成信号（由遥测信号根据配置方案生成）
  DI = 2,  //	遥信信号（数字输入量，包含多态数字输入量）
  AI = 3,  //	遥测信号（模拟输入量）
  DO = 4,  //	遥控信号（数字输出量）
  AO = 5   //	遥调信号（模拟输出量）
};

const static std::unordered_map<std::string, EnumType> strType2EnumType{{"阈值", EnumType::TI},
                                                                        {"遥信", EnumType::DI},
                                                                        {"遥测", EnumType::AI},
                                                                        {"遥控", EnumType::DO},
                                                                        {"遥调", EnumType::AO}};

//告警事件等级
enum class EnumAlarmLevel {
  NOALARM = 0,   //		无告警
  CRITICAL = 1,  //		一级告警
  MAJOR = 2,     //		二级告警
  MINOR = 3,     //	  三级告警
  HINT = 4       //		四级告警
};

//监控点数据代表的事件状态
enum class EnumState {
  NOALARM = 0,   //		正常数据
  CRITICAL = 1,  //		一级告警
  MAJOR = 2,     //		二级告警
  MINOR = 3,     //		三级告警
  HINT = 4,      //		四级告警
  OPEVENT = 5,   //		操作事件
  INVALID = 6    //		无效数据
};

//告警事件起始/结束标志
enum class EnumFlag {
  BEGIN = 0,  //	开始
  END = 1     //	结束
};

//监控点配置模板选项
enum class EnumConfigOption {
  ONE = 1,    //	配置方案1
  TWO = 2,    //	配置方案2
  THREE = 3,  //	配置方案3
  FOUR = 4    //	配置方案4
};

//枚举表示不了空，不直接使用char
class EnumDeviceMeanings {
 public:
  constexpr static const char *None = "";           //	遥测、阈值信号忽略本项
  constexpr static const char *Normal = "0";        //	信号为遥信量，表示“正常”
  constexpr static const char *Alarm = "1";         //	信号为遥信量，表示“告警”
  constexpr static const char *Connected = "2";     //	信号为遥控量，表示“通”的操作
  constexpr static const char *Disconnected = "3";  //	信号为遥控量，表示“断”的操作
  constexpr static const char *Running = "4";       //	信号为遥控量，表示“运行”的操作
  constexpr static const char *Stop = "5";          //	信号为遥控量，表示“停止”的操作
  constexpr static const char *Assignment = "6";    //	信号为遥调量，表示“赋值”的操作
  constexpr static const char *Increase = "7";      //	信号为遥调量，表示“增加”的操作
  constexpr static const char *Decrease = "8";      //	信号为遥调量，表示“减少”的操作
};

}  // namespace xboard
}  // namespace xbrother