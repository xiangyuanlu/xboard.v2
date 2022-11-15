#pragma once

#include <functional>
#include <memory>
#include <mutex>
#include <thread>

// #include "ThreadPool/ThreadPool.h"
#include "snmpdef/snmp_option.h"

namespace xbrother {
namespace xboard {

//写测点，rid，value
using ControlCallFunc =
    std::function<int(const std::string&, const std::string&)>;

class SnmpService {
 public:
  static SnmpService& GetInstance() {
    static SnmpService instance;
    return instance;
  }
  SnmpService(const SnmpService&) = delete;
  SnmpService& operator=(const SnmpService&) = delete;

  bool Init(ControlCallFunc callfunc, int restartInterval,
            int processThreadNum = 1);
  bool UpdateOption(const SnmpOption& option);
  bool Start();
  bool Stop();

 private:
  bool StartServer();
  void StopServer();
  void CheckAndProcess();
  void HandleReq();

 private:
  SnmpService();
  void BuildResponse(Snmp_pp::Pdu& pdu, unsigned short _mode);

  ControlCallFunc controlFunc;

  std::thread m_pollThread;  // socket轮询线程
  // std::unique_ptr<ThreadPool> m_processThreadPool;  //处理线程池

  SnmpOption m_option;  //配置

  bool m_bRunFlag;
  int m_fdUdpSocket;    // socket文件描述符
  int restartInterval;  // socket无法处理时的等待延时,毫秒
  //控制更新配置
  std::mutex m_mutex;
};

}  // namespace xboard
}  // namespace xbrother