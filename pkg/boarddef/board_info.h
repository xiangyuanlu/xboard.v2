#pragma once

#include <map>

#include "spot_value.h"

enum XbrotherValueType : unsigned char
{
  VInt = 1,
  VFloat,
  VString
};

// 1：参数（analog），2：状态(digit)，3：控制(control)，4：告警(alarm)，5：配置(config)
enum XbrotherSpotType : unsigned char
{
  SAnalog = 1,
  SDigit,
  SControl,
  SAlarm,
  SConfig
};

// 设备中断策略类型
// IRTCommandError: 连续通信异常次数
// IRTCommandFailed: 连续不回包次数
// IRTSpotError: 连续通信异常测点占比,
enum InterruptRule : unsigned char
{
  IRTCommandError = 1,
  IRTCommandFailed,
  IRTSpotError
};

struct BoardStatus
{
  std::string resource_id; // 板卡id，平台生成
  std::string name;        // 板卡名称
  bool is_collect;         // 是否采集
  XbrotherStatus status;   // 板卡状态
  int error_code;
};

struct BoardInfo
{
  std::string resource_id;          // 板卡id，平台生成
  std::string name;                 // 板卡名称
  std::string board_type;           // 板卡类型
  bool is_template_board;           // 是否模板设备
  uint32_t limit_interval;          // 采集间隔
  bool is_collect;                  // 是否采集
  std::string driver;               // 动态库名称
  std::string protocol;             // 协议名称
  std::string protocol_param;       // 协议参数
  std::string transfer_param;       //  通信方式为串口协议的才有通信参数
  InterruptRule rule;               // 中断规则
  std::string interrupt_rule_param; // 中断规则参数

  std::map<std::string, std::string> reserved_fields; //预留字段
};
