#pragma once

#include <string>

//设备中断策略类型
//IRTCommandError: 连续通信异常次数
//IRTCommandFailed: 连续不回包次数
//IRTSpotError: 连续通信异常测点占比,
enum InterruptRule : unsigned char
{
    IRTCommandError = 1,
    IRTCommandFailed,
    IRTSpotError
};

struct BoardStatus
{
    std::string resource_id;
    std::string name;
    bool is_collect;
    int status;
    int error_code;
};


struct BoardInfo {
    string resource_id;
    string name;
    string board_type;
    bool is_template_board;
    uint32_t limit_interval;
    uint8_t retry_times;
    bool is_collect;
    string driver;
    string protocol;
    string protocol_param;
    string transfer_param;  // 通信方式为串口协议的才有通信参数
    InterruptRule rule;
    string interrupt_rule_param;

    map<string, string> reserved_fields;  //预留字段
};