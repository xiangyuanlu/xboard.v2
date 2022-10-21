#pragma once

#include "internal/pkg/config/subscribeconf.h"

namespace xbrother {

//插件管理器配置
struct PluginMgrConf {
  std::string event;          //事件配置
  std::string protocol_path;  //协议目录
  std::string plugin_path;    //插件目录

  XPACK(O(event, protocol_path, plugin_path));
};

//选项数据库配置
struct OptionDBConf {
  std::string name;  //数据库名称
  std::string conf;  //数据库配置文件

  XPACK(O(name, conf));
};

//规则配置
struct RuleConf {
  std::string rule_path;  //规则路径
  XPACK(O(rule_path));
};

//事件配置，对应event.json
struct EventConf {
  PluginMgrConf plugin_manager;
  OptionDBConf optionDB;
  SubscribeConf subscribe;
  RuleConf rule;

  XPACK(O(plugin_manager, optionDB, subscribe, rule));
};

}  // namespace xbrother
