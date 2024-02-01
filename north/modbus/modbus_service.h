#pragma once

#include <functional>
#include <thread>

#include "modbusdef/modbus_conf.h"
#include "modbusdef/modbus_define.h"
#include "third_party/modbus/inc/common/modbus-tcp.h"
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

  bool Init(ControlCallFunc callfunc, const std::shared_ptr<ModbusConf>& cfg);
  bool UpdateOption(const ModbusOption& option);
  int Start();
  void Stop();

 private:
  ModbusService();

  int StartServer();
  void StopServer();

  void modbusServerPoll();
  bool HandleReq(const uint8_t* query);

  ControlCallFunc controlFunc;
  std::thread m_pollThread;  // socket轮询线程
  // std::unique_ptr<ThreadPool> m_processThreadPool;  //处理线程池
  ModbusOption m_option;  // snmp配置
  //配置,注意只读,只允许并且必须在外部变化时在init中改变指向的值
  std::shared_ptr<ModbusConf> m_cfg;

  bool m_bRunFlag;
  int m_modbusSocket;   // socket文件描述符
  modbus_t* m_ctx;
  modbus_mapping_t* m_mb_mapping;
  //控制更新配置
  std::mutex m_mutex;
};

}  // namespace xboard
}  // namespace xbrother