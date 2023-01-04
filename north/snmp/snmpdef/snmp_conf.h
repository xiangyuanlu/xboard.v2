#pragma once
#include <string>

#include "third_party/xpack/json.h"

struct ArgumentsConf {
  std::string unknownRid;         //不存在的rid
  std::string defaultValue;       //初始值
  std::string disconnectValue;    //丢失连接的值
  std::string unknownOidValue;    //未定义的oid值
  std::string unknownErrorValue;  //有定义但没获取到的值
  XPACK(O(defaultValue, disconnectValue, unknownOidValue, unknownErrorValue));
};

struct StaticOIDConf {
  std::string systemName;  //系统名称OID
  XPACK(O(systemName));
};

struct SnmpTableConf {
  std::string allTablePath;      //总表位置
  std::string defaultTablePath;  //导出默认表临时位置
  std::string diyTablePath;      //自定义点表位置
  std::string tempTablePath;     //导入表临时位置
  XPACK(O(allTablePath, defaultTablePath, diyTablePath, tempTablePath));
};

struct SnmpServiceConf {
  int processThreadNum;  //处理请求的并发线程数量,暂使用单线程并发，未实现线程池22-10-19
  int expiredTime;  // OID起点标识缓存过期时间,秒,小于等于0时永久保存
  int repostInterval;  //调资源接口失败时重新调用的间隔
  int maxRepostNum;  //调用资源接口失败时重新调用的最大重试次数,小于1时总是重试
  XPACK(O(processThreadNum, expiredTime, repostInterval, maxRepostNum));
};

struct SnmpConf {
  ArgumentsConf argumentsConf;  //自定义特殊值
  StaticOIDConf staticOIDConf;  //静态OID配置
  SnmpTableConf tableConf;      //资源表路径
  SnmpServiceConf serviceConf;  //服务配置，需要根据实际设备调整
  XPACK(O(argumentsConf, staticOIDConf, tableConf, serviceConf));
};