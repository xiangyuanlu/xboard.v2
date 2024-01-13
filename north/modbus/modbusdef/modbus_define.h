
#pragma once
#include <map>
#include <shared_mutex>
#include <unordered_map>
#include <variant>

#include "pkg/boarddef/spot_value.h"

namespace xbrother {
namespace xboard {
// MODBUS动作flag
#define MODBUS_EXPORT "1"
#define MODBUS_EXPORT_DIY "-1"
#define MODBUS_START "start"
#define MODBUS_UPDATE_ALL "update"
//进度从0开始，current=total时表示已经成功
//更新默认资源分三步：更新资源、解析资源、应用资源
#define MODBUS_UPDATE_DEFAULT_STEP 3
//更新自定义资源分四步：更新资源、加载资源表、解析资源、应用资源
#define MODBUS_UPDATE_DIY_STEP 4
//导出默认资源表分大约四步：更新资源、解析设备测点资源、解析静态资源、保存资源
#define MODBUS_EXPORT_DEFAULT_STEP 4

//读写权限
enum ValueAccess : char { VRead = 'r', VWrite = 'w', VReadWrite = 'x' };
//进度信息状态
enum MsgStatus {
  Loading = 1,  //加载
  Finished,     //完成
  Waiting,      //等待
  Disabled      //失效
};

//数对的哈希函数,用于绑定设备编码和测点ID作为测点的一个唯一标识
struct hash_pair {
  template <class T1, class T2>
  size_t operator()(const std::pair<T1, T2>& p) const {
    auto hash1 = std::hash<T1>{}(p.first);
    auto hash2 = std::hash<T2>{}(p.second);
    return hash1 ^ hash2;
  }
};

//基于SpotValue
struct RegValue {
  RegValue();
  //主要用于设备和静态资源的构造
  RegValue(std::string _value);
  //主要用于测点的构造
  RegValue(std::string _resourceID, std::string _access, std::variant<int, std::string> _value = "-99999",
           bool _integer = false);
  std::string resourceID;  //资源ID
  std::variant<int, std::string> value;
  bool isInteger;
  ValueAccess valueAccess;  //读写权限
};

//信号点名称、信号点reg、值类型、测点ID、固定点值、读写权限、描述
struct StaticRegValue {
  StaticRegValue() {
    value = "AU02-MODBUS北向";
    description = "系统名称";
  }
  std::string reg;
  std::string value;
  std::string description;
};

//线程安全的静态资源map注意有序
class StaticValueMap {
 public:
  void SetValue(std::map<std::string, StaticRegValue>&& valueMap);
  void SetValue(const std::string& sKey, const std::string& sValue);
  void SetValue(const std::string& sKey, const StaticRegValue& sValue);

  const std::map<std::string, StaticRegValue>& Content();
  void Clear();

 private:
  //信号点名称-(reg、值、描述)
  std::map<std::string, StaticRegValue> m_valueMap;
  std::mutex m_mtx;
};

//服务配置
struct ModbusOption {
  ModbusOption() {
    port = 502;
    connNum = 5;
  }

  ModbusOption(int p, int conn) {
    port = p;
    connNum = conn;
  }

  int port;                       // 监听端口号
  int connNum;                    // 连接数量
};
}  // namespace xboard
}  // namespace xbrother