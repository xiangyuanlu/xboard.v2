
#pragma once
#include <arpa/inet.h>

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

// 推送规则
enum PushRule { DefualtPush = 1, DiyPush = -1 };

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

typedef std::unordered_map<std::pair<std::string, std::string>,
                           std::pair<std::string, std::string>, hash_pair>
    DelegateRID2REGMap;

//基于SpotValue
struct RegValue {
  RegValue();
  //主要用于设备和静态资源的构造
  RegValue(uint16_t val);
  //主要用于测点的构造
  RegValue(const std::string &resourceid, const std::string &access,
           uint8_t code = 4, uint16_t val = 0, bool integer = false);
  std::string resourceID;  //资源ID
  uint16_t value;
  uint8_t funcCode;  // 功能码
  bool isInteger;
  ValueAccess valueAccess;  //读写权限
};

struct ModbusRequest {
  uint16_t protocolId;
  uint16_t length;
  uint8_t unitId;
  uint8_t functionCode;
  uint16_t startAddress;
  uint16_t registerCount;

  ModbusRequest(const uint8_t *query) {
    this->protocolId = ntohs(*reinterpret_cast<uint16_t *>(query[2]));
    this->length = ntohs(*reinterpret_cast<uint16_t *>(query[4]));
    this->unitId = query[6];
    this->functionCode = query[7];
    this->startAddress = ntohs(*reinterpret_cast<uint16_t *>(query[8]));
    this->registerCount = ntohs(*reinterpret_cast<uint16_t *>(query[10]));
  };
};

struct RegFunCode {
  RegFunCode(uint16_t addr, uint8_t code = 4)
      : address(addr), functionCode(code){};
  struct Hash {
    std::size_t operator()(const std::shared_ptr<RegFunCode> &rhs) const {
      return std::hash<uint16_t>()(rhs->address);
    }
  };

  struct Equal {
    bool operator()(const std::shared_ptr<RegFunCode> &ls,
                    const std::shared_ptr<RegFunCode> &rhs) const {
      return ls->address == rhs->address;
    }
  };

  uint8_t functionCode;
  uint16_t address;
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