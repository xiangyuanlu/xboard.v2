#pragma once

#include <unordered_map>

namespace xbrother {
namespace xboard {

#define NULL_FAILURE_CAUSE "NULL"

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
  NOALARM = 0,  //正常数据
  INVALID = 1   //无效数据
};

//告警事件起始/结束标志
enum class EnumFlag {
  BEGIN = 0,  //开始
  END = 1     //结束
};

}  // namespace xboard
}  // namespace xbrother