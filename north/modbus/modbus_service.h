#pragma once

#include <functional>
#include <thread>

#include "snmpdef/snmp_conf.h"
#include "snmpdef/snmp_define.h"
namespace xbrother {
namespace xboard {

struct KeptOIDInfo {
  KeptOIDInfo() { originOID = "", lastOID = "", nextExpiredTime = 0; }
  KeptOIDInfo(const char* _originOID, const char* _lastOID,
              time_t _nextExpiredTime)
      : originOID(_originOID),
        lastOID(_lastOID),
        nextExpiredTime(_nextExpiredTime) {}
  std::string originOID;
  std::string lastOID;
  time_t nextExpiredTime;
};

//写测点，rid，value
using ControlCallFunc =
    std::function<int(const std::string&, const std::string&)>;

class ModbusService {
 public:
  static ModbusService& GetInstance() {
    static ModbusService instance;
    return instance;
  }
  ModbusService(const ModbusService&) = delete;
  ModbusService& operator=(const ModbusService&) = delete;

  bool Init(ControlCallFunc callfunc, const std::shared_ptr<SnmpConf>& cfg);
  bool UpdateOption(const SnmpOption& option);
  int Start();
  void Stop();

 private:
  ModbusService();

  int StartServer();
  void StopServer();

  void CheckAndProcess();
  void CheckExpired();
  void HandleReq();

  void BuildSet(Snmp_pp::Pdu& pdu);
  void BuildGet(Snmp_pp::Pdu& pdu);
  void BuildGetNext(Snmp_pp::Pdu& pdu, uint32_t addr);

  ControlCallFunc controlFunc;
  std::thread m_pollThread;  // socket轮询线程
  // std::unique_ptr<ThreadPool> m_processThreadPool;  //处理线程池
  SnmpOption m_option;  // snmp配置
  //配置,注意只读,只允许并且必须在外部变化时在init中改变指向的值
  std::shared_ptr<SnmpConf> m_cfg;
  //"客户端"的next起点 addr - <start,last,time>
  std::unordered_map<uint32_t, KeptOIDInfo> clientOIDInfo;

  bool m_bRunFlag;
  bool m_checkExpired;  //是否需要检查过期，依据是expiredTime>0
  int m_fdUdpSocket;    // socket文件描述符
  //控制更新配置
  std::mutex m_mutex;
};

}  // namespace xboard
}  // namespace xbrother