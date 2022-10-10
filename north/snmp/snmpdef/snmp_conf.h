#include <string>

#include "third_party/xpack/json.h"

struct DIYValueConf {
  std::string defaultValue;       //初始值
  std::string disconnectValue;    //丢失连接的值
  std::string unknownOidValue;    //未定义的oid值
  std::string unknownErrorValue;  //有定义但没获取到的值
  XPACK(O(defaultValue, disconnectValue, unknownOidValue, unknownErrorValue));
};

struct SnmpConf {
  std::string defaultTablePath;  //默认点表位置
  std::string diyTablePath;      //自定义点表位置
  DIYValueConf diyValue;         //自定义特殊值
  XPACK(O(defaultTablePath, diyTablePath, diyValue));
};