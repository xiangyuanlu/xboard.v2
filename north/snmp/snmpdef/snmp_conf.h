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

struct SnmpTableConf {
  std::string defaultTablePath;  //总表位置
  std::string diyTablePath;      //自定义点表位置
  std::string tempTablePath;  //临时点表位置，用于导出和导入时临时保存
  XPACK(O(defaultTablePath, diyTablePath, tempTablePath));
};

struct SnmpServiceConf {
  int processThreadNum;  //处理请求的并发线程数量
};

struct SnmpConf {
  ArgumentsConf argumentsConf;  //自定义特殊值
  SnmpTableConf tableConf;      //资源表路径
  SnmpServiceConf serviceConf;  //服务配置，需要根据实际设备调整
  XPACK(O(argumentsConf, tableConf));
};