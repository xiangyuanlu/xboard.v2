#pragma once

#include "internal/pkg/config/datatransitconf.h"
#include "internal/pkg/config/subscribeconf.h"

namespace xbrother {

//插件管理器配置
struct PluginMgrConf {
  std::string norths;         //北向代理基础配置（名称、协议、插件文件等）
  std::string protocol_path;  //协议目录
  std::string plugin_path;    //插件目录

  XPACK(O(norths, protocol_path, plugin_path));
};

//选项数据库配置
struct OptionDBConf {
  std::string name;  //数据库名称
  std::string conf;  //数据库配置文件

  XPACK(O(name, conf));
};

struct NorthPlugin {
  uint16_t topicCount;
  uint16_t maxThread;
  uint16_t timeInterval;
  std::string format;
  std::string reserved;
  XPACK(O(topicCount, maxThread, timeInterval, format, reserved));
};

//北向服务配置，对应north.json
struct NorthConf {
  PluginMgrConf plugin_manager;
  OptionDBConf optionDB;
  DataTransitConf datatransit;
  SubscribeConf subscribe;
  NorthPlugin northPlugin;
  XPACK(O(plugin_manager, optionDB, datatransit, subscribe, northPlugin));
};

}  // namespace xbrother
