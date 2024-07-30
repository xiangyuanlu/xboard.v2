#pragma once

#include <atomic>
#include <functional>
#include <thread>

#include "modbus/inc/common/modbus-private.h"
#include "modbus/inc/common/modbus-tcp.h"
#include "modbusdef/modbus_conf.h"
#include "modbusdef/modbus_define.h"
namespace xbrother {
namespace xboard {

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

  bool Init(const ControlCallFunc& callfunc);
  bool UpdateOption(const ModbusOption& option);
  int Start();
  void Stop();

 private:
  ModbusService();

  int StartServer();
  void StopServer();

  void modbusServerPoll();
  int HandleReq(const uint8_t* req, int msgLen, uint8_t* rsp);
  int ResponseException(sft_t* sft, int exception_code, uint8_t* rsp);

  ControlCallFunc controlFunc;
  std::thread m_pollThread;  // socket轮询线程
  // std::unique_ptr<ThreadPool> m_processThreadPool;  //处理线程池
  ModbusOption m_option;  // snmp配置

  std::atomic_bool m_bRunFlag;
  int m_modbusSocket;   // socket文件描述符
  modbus_t* m_ctx;
  //控制更新配置
  std::mutex m_mutex;
  std::vector<int> m_set;
};

}  // namespace xboard
}  // namespace xbrother