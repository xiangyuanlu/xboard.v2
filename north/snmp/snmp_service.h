#pragma once

#include <memory>
#include <mutex>
#include <thread>
#include <vector>

#include "snmp_pp/auth_priv.h"
#include "snmp_pp/collect.h"
#include "snmp_pp/notifyqueue.h"
#include "snmp_pp/snmp_pp.h"
#include "snmp_pp/snmpmsg.h"
#include "snmpdef/snmp_option.h"

namespace xbrother {
namespace xboard {

class SnmpService {
 public:
  static SnmpService& GetInstance() {
    static SnmpService instance;
    return instance;
  }
  SnmpService(const SnmpService&) = delete;
  SnmpService& operator=(const SnmpService&) = delete;

  bool Load(char version, const SnmpOptionV12& option);
  bool Start();
  bool Stop();

 private:
  bool StartServer();
  void StopServer();
  void CheckAndProcess();
  void HandleReq();

 private:
  SnmpService();
  Snmp_pp::SnmpMessage ParseMessage(std::vector<unsigned char>& buff);
  Snmp_pp::SnmpMessage BuildResponse(Snmp_pp::Pdu& pdu);
  std::thread m_threadCheckAndProcess;  //处理线程
  SnmpOptionV12 m_option;               //配置
  // std::unique_ptr<ISnmpOption> m_option;  //配置
  bool m_bRunFlag;
  Snmp_pp::snmp_version m_version;  // snmp版本
  int m_fdUdpSocket;                // socket文件描述符
  uint32_t lastNorthTime;
  //控制更新配置
  std::mutex m_mutex;
};

}  // namespace xboard
}  // namespace xbrother