#pragma once

#include "internal/pkg/config/subscribeconf.h"

namespace xbrother {

//插件管理器配置
struct EventPluginConf {
  std::string event;          //事件配置
  std::string protocol_path;  //协议目录
  std::string plugin_path;    //插件目录

  XPACK(O(event, protocol_path, plugin_path));
};

//选项数据库配置
struct EventDBConf {
  std::string name;  //数据库名称
  std::string path;  //数据库文件路径

  XPACK(O(name, path));
};

//规则配置
struct RuleConf {
  std::string rule_path;  //规则路径
  XPACK(O(rule_path));
};

//执行顺序
struct ExecOrder {
  std::string first;
  std::string second;
  std::string third;
  XPACK(O(first, second, third));
};

struct ComIdToName {
  int id;
  std::string name;
  XPACK(O(id, name));
};

struct EventCache {
  int queueSize;
  int sleepInterval;
  int batchSize;
  XPACK(O(queueSize, sleepInterval, batchSize));
};

//事件配置，对应event.json
struct EventConf {
  EventPluginConf eventPlugin;
  EventDBConf eventDB;
  SubscribeConf subscribe;
  EventCache eventCache;
  RuleConf rule;
  ExecOrder order;
  std::vector<ComIdToName> alarmType;
  std::vector<ComIdToName> alarmLevel;
  std::vector<ComIdToName> confirmStatus;
  XPACK(O(eventPlugin, eventDB, subscribe, eventCache, rule, order, alarmType, alarmLevel, confirmStatus));
};

}  // namespace xbrother
