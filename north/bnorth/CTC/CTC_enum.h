#pragma once

//报文返回结果
enum class EnumResult {
  FAILURE = 0,  //失败
  SUCCESS = 1   //成功
};

//失败原因
enum class EnmuFailure {
  USERNAME_ERROR = 1,      //	用户名错
  PASSWORD_ERROR = 2,      //	密码错
  SUID_ERROR = 3,          //	错误的SUID
  DEVICEID_ERROR = 4,      //	错误的广义设备ID
  SPID_ERROR = 5,          //	错误的SPID
  IP_ERROR = 6,            //	IP错误
  NOFILE_ERROR = 7,        //	没有文件
  CONFIG_CHECK_ERROR = 8,  //	配置验证失败
  CONFIG_ERROR = 9,        //	配置方案选项值超出范围
  DATA_FORMAT_ERROR = 10,  //	数据格式错
  CTRL_TIMEOUT = 11,       //	控制超时
  CTRL_PARA_ERROR = 12,    //	控制参数错
  IP_OUTOFACL_ERROR = 13,  //	IP不在ACL范围
  NOFILEDIR_ERROR = 14,    //	文件目录不存在
  AlarmTime_NULL = 15,     //	告警开始时间为空或者告警开始时间的年份错误
  AlarmTrigger_NULL = 16,  //	告警触发值为空
  AlarmLevel_NULL = 17,    //	告警级别为空或者不规范
  AlarmFlag_NULL = 18,     //	告警标识为空或不规范
  AlarmNum_ERROR = 19,     //	一条报文包含超过约定数量的告警信息或者报文中的告警信息为空
  AlarmSN_ERROR =
      20,  //	告警序号为空或者其长度不等于10位数字或者大于4294967295（此数据为十进制整数的最大值，若大于会溢出）
  Alarm_ERROR = 21,           //	告警标识为END，但告警结束时间为空
  Alarm_Sending_Failed = 22,  //	FSU向SC发送告警失败
  Alarm_Failed = 23,          // SU存在发送失败的告警
  OTHER_ERROR = 9999          //其他错误
};

//监控点种类
enum class EnumType {
  TI = 1,  //	阈值生成信号（由遥测信号根据配置方案生成）
  DI = 2,  //	遥信信号（数字输入量，包含多态数字输入量）
  AI = 3,  //	遥测信号（模拟输入量）
  DO = 4,  //	遥控信号（数字输出量）
  AO = 5   //	遥调信号（模拟输出量）
};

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

//枚举表示不了空，不使用
// enum class EnumDeviceMeanings : char {
//   None = '',           //遥测、阈值信号忽略本项
//   Normal = '0',        //	信号为遥信量，表示“正常”
//   Alarm = '1',         //	信号为遥信量，表示“告警”
//   Connected = '2',     //	信号为遥控量，表示“通”的操作
//   Disconnected = '3',  //	信号为遥控量，表示“断”的操作
//   Running = '4',       //	信号为遥控量，表示“运行”的操作
//   Stop = '5',          //	信号为遥控量，表示“停止”的操作
//   Assignment = '6',    //	信号为遥调量，表示“赋值”的操作
//   Increase = '7',      //	信号为遥调量，表示“增加”的操作
//   Decrease = '8'       //	信号为遥调量，表示“减少”的操作
// };