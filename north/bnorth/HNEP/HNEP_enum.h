#pragma once

#include <unordered_map>

namespace xbrother {
namespace xboard {

#define NULL_VALUE "NULL"

//报文返回结果
enum class EnumResult {
  FAILURE = 0,  //失败
  SUCCESS = 1   //成功
};

//监控点种类
enum class EnumType {
  DO = 1,  //	遥控信号（数字输出量）
  AO = 2,  //	遥调信号（模拟输出量）
  AI = 3,  //	遥测信号（模拟输入量）
  DI = 4   //	遥信信号（数字输入量，包含多态数字输入量）
};

//告警事件等级
enum class EnumLevel {
  NOALARM = 0,   //无告警
  CRITICAL = 1,  //一级告警
  MAJOR = 2,     //二级告警
  MINOR = 3,     //三级告警
  HINT = 4       //四级告警
};

//信号值的状态
enum class EnumState {
  NORMAL = 0,  //正常数据
  INVALID = 1  //无效数据
};

//告警事件起始/结束标志
class EnumFlag {
 public:
  constexpr static const char *BEGIN = "BEGIN";
  constexpr static const char *END = "END";
};

//失败原因，协议未严格要求，建议优先使用平台error_code,error_msg

//基本的失败原因，自定义
class EnumFailureCause {
 public:
  constexpr static const char *DEVICE_NOT_EXIST = "device not exist";
  constexpr static const char *SPOT_NOT_EXIST = "spot not exist";
  constexpr static const char *TIME_FORMAT_ERROR = "time format error";
  constexpr static const char *ROOT_ACCESS_ERROR = "su does not root access";
};

}  // namespace xboard
}  // namespace xbrother