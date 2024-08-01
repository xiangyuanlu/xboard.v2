#pragma once
#include <string>

#include "third_party/xpack/json.h"

struct ArgumentsConf {
  std::string unknownRid;         //不存在的rid
  std::string defaultValue;       //初始值
  std::string disconnectValue;    //丢失连接的值
  std::string unknownErrorValue;  //有定义但没获取到的值
  XPACK(O(unknownRid, defaultValue, disconnectValue, unknownErrorValue));
};

struct FileConf {
  std::string ModbusHome;       // modbus文件目录
  std::string defaultMapper;  //默认规则映射总表
  std::string defaultFile;    //默认规则资源表
  std::string diyFile;  //使用的自定义规则资源表(将会在页面显示名称)
  std::string tempFile;  //导入的临时表自定义规则表
  std::string diyMapper;  //自定义映射表
  std::string uploadDiyfile;
  XPACK(O(ModbusHome, defaultMapper, defaultFile, diyFile, tempFile, diyMapper,
          uploadDiyfile));
};

struct ModbusServiceConf {
  int processThreadNum;  //处理请求的并发线程数量,暂使用单线程并发，未实现线程池22-10-19
  int expiredTime;  // 起点标识缓存过期时间,秒,小于等于0时永久保存
  int repostInterval;  //调资源接口失败时重新调用的间隔
  int maxRepostNum;  //调用资源接口失败时重新调用的最大重试次数,小于1时总是重试
  XPACK(O(processThreadNum, expiredTime, repostInterval, maxRepostNum));
};

struct ModbusConf {
  ArgumentsConf argumentsConf;  //自定义特殊值
  FileConf fileConf;            //资源表路径
  ModbusServiceConf serviceConf;  //服务配置，需要根据实际设备调整
  XPACK(O(argumentsConf, fileConf, serviceConf));
};