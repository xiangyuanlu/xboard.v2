#pragma once

#include <vector>

#include "internal/pkg/config/datatransitconf.h"
#include "internal/pkg/config/haconf.h"
#include "internal/pkg/config/resourceconf.h"

//抓包状态，0停止抓包，1启动抓包
enum CaptureStatus : unsigned char { CAPTURE_STATUS_STOP, CAPTURE_STATUS_START };
// 抓包存储模式，0本地存储，1远端存储
enum CaptureMode : unsigned char { CAPTURE_LOCAL_STORAGE, CAPTURE_REMOTE_STORAGE };
// 抓包方式，0不循环，1循环采集
enum CaptureRecycle : unsigned char { CAPTURE_NO_RECYCLE, CAPTURE_RECYCLE };
// 仅抓异常，0不抓，1抓
enum CaptureAbnormal : unsigned char { CAPTURE_NORMAL, CAPTURE_ONLY_ABNORMAL };

namespace xbrother {

//产品及版本配置
struct CommonConf {
  std::string version;
  std::string product;

  XPACK(O(version, product));
};

//失败队列配置
struct FailQueueConf {
  int capacity;
  int sleepInterval;

  XPACK(O(capacity, sleepInterval));
};

//命令优先级配置
struct PriorityConf {
  int analog;
  int digital;
  int control;
  int alarm;
  int config;

  XPACK(O(analog, digital, control, alarm, config));
};

//协程配置
struct CoroutineConf {
  int minThreadNumber;  //最小系统线程数
  int maxThreadNumber;  //最大系统线程数

  XPACK(O(minThreadNumber, maxThreadNumber));
};

//取代配置
struct SubstituteConf {
  std::string  path;    //最小系统线程数
  bool         persist; //最大系统线程数

  XPACK(O(path, persist));
};


// AgentManger配置
struct AgentMgrConf {
  std::string agents;             //采集代理基础配置（名称、协议、插件文件等）
  std::string template_path;      //点表目录
  std::string protocol_path;      //协议目录
  std::string alp_protocol_path;  //新协议文件目录
  std::string plugin_path;        //插件目录
  std::string virtual_path;       //虚拟设备目录
  std::string lua_extra_library;  // lua额外库加载列表
  std::string break_off_value;    //预设中断值
  std::string collect_rule;       //采集逻辑
  FailQueueConf failQueue;        //失败队列配置
  CoroutineConf coroutine;        //协程配置（线程数）
  PriorityConf default_priority;  //命令优先级配置
  std::string repeat_push_interval;       //周期性测点推送时间间隔，单位：秒；如果不填或者填0则关闭周期推送
  std::string collect_thread_watchdog_check_interval_ms;     //采集线程狗检查间隔，单位：毫秒
  std::string collect_thread_watchdog_stall_ms;              //采集线程心跳停滞阈值，单位：毫秒
  std::string collect_thread_watchdog_restart_cooldown_ms;   //采集线程重启冷却时间，单位：毫秒
  std::string collect_thread_watchdog_max_interrupt_attempts;  //采集线程唤醒最大尝试次数
  XPACK(O(agents, template_path, protocol_path, alp_protocol_path, plugin_path, virtual_path, lua_extra_library, break_off_value, collect_rule, failQueue, coroutine, default_priority, repeat_push_interval, collect_thread_watchdog_check_interval_ms, collect_thread_watchdog_stall_ms, collect_thread_watchdog_restart_cooldown_ms, collect_thread_watchdog_max_interrupt_attempts));
};

//下游处理器topic配置
struct PublishConf {
  std::string valueTopic;  //推送测点的topic
  std::string eventTopic;  //推送事件的topic
  int pushInterval;        //推送时间间隔

  XPACK(O(valueTopic, eventTopic, pushInterval));
};

struct CapCmdConf {
  std::string path;
  bool persist;
  XPACK(O(path, persist));
};

// 部署 HA 信息（KE 部署下由 confd 从 KV 渲染），对应 collect_ke.json 中 ha 段。
//
// 字段来源：
//   - ha_mode      <- confd /deployment/haMode
//                    （空字符串表示未部署 HA / 单机模式）
//   - service_host <- confd /service/serviceHost
//                    （逗号分隔的主机列表，例 "192.168.1.10,192.168.1.11"，
//                     单机部署可为空）
struct DeploymentHaConf {
  std::string ha_mode;
  std::string service_host;

  XPACK(O(ha_mode, service_host));

  // 是否容灾热备模式（大小写、Unicode 连字符已规范化）
  bool IsDisasterRecoveryHotStandby() const {
    return IsDisasterRecoveryHotStandbyMode(ha_mode);
  }

  // 把 service_host 拆成 host 列表，仅按逗号切分，去掉空白；
  // 不去重、不解析端口（service_host 设计上就是纯 host 列表）
  std::vector<std::string> ServiceHostList() const {
    std::vector<std::string> out;
    if (service_host.empty()) return out;
    const char* ws = " \t\n\r\f\v";
    std::string::size_type start = 0;
    while (start <= service_host.size()) {
      auto comma = service_host.find(',', start);
      auto piece = (comma == std::string::npos)
                       ? service_host.substr(start)
                       : service_host.substr(start, comma - start);
      auto b = piece.find_first_not_of(ws);
      auto e = piece.find_last_not_of(ws);
      if (b != std::string::npos) {
        out.emplace_back(piece.substr(b, e - b + 1));
      }
      if (comma == std::string::npos) break;
      start = comma + 1;
    }
    return out;
  }
};

//采集服务配置，对应collect.json
struct CollectConf {
  CommonConf common;
  ResourceConf resource;
  AgentMgrConf agent_manager;
  DataTransitConf datatransit;
  PublishConf publish;
  SubstituteConf substitute;      //取代配置
  CapCmdConf capCmd;
  DeploymentHaConf ha;            // KE 部署 HA 信息；非 KE/单机部署可缺省

  XPACK(O(common, resource, agent_manager, datatransit, publish, substitute,
          capCmd, ha));
};

}  // namespace xbrother
