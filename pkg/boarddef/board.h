#pragma once

#include <string>

enum XbrotherStatus : unsigned char
{
    CommunicationError,
    Normal,
    StopCollect = 30
};

enum XbrotherValueType : unsigned char
{
    VInt = 1,
    VFloat,
    VString
};

//1：参数（analog），2：状态(digit)，3：控制(control)，4：告警(alarm)，5：配置(config)
enum XbrotherSpotType : unsigned char
{
    SAnalog = 1,
    SDigit,
    SControl,
    SAlarm,
    SConfig
};

struct SpotValue
{
    std::string resource_id;
    std::variant<int, double, string> value;
    XbrotherStatus status;
    uint64_t timestamp;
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
    // 板卡id，平台生成
    std::string resource_id;

    // 板卡名称
    std::string name;

    // 是否采集
    bool is_collect;

    // 板卡状态
    int status;
    int error_code;
};

struct BoardInfo
{
    // 板卡id，平台生成
    string resource_id;

    // 板卡名称
    string name;

    // 板卡类型
    string board_type;
    
    // 是否模板设备
    bool is_template_board;
    uint32_t limit_interval;     // 采集间隔
    bool is_collect;             // 是否采集
    string driver;               // 动态库名称
    string protocol;             // 协议名称
    string protocol_param;       // 协议参数
    string transfer_param;       //  通信方式为串口协议的才有通信参数
    InterruptRule rule;          // 中断规则
    string interrupt_rule_param; // 中断规则参数

    map<string, string> reserved_fields; //预留字段
};