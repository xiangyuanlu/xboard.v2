
#pragma once

#include <pthread.h>

#include <condition_variable>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "../iec61850Interface.h"
#include "hal_thread.h"
#include "iec61850_client.h"

class IEC61850Singleconnection : public iec61850::IConnection {
 public:
  std::mutex mu;                        //保护 running conn
  IedConnection RunningConn = nullptr;  // 这个其实是指针
  std::string RunningIP;
  IedConnection ConnA = nullptr;

  //   std::thread TcpAliveKeeper;
  std::thread TcpRecoverer;

  std::mutex mu_terminalflag;
  bool terminalflag = 1;

  void setTerminalFlag(bool i);
  bool getTerminalFlag() override;

  IEC61850Singleconnection(std::shared_ptr<NetParam> net);
  ~IEC61850Singleconnection();

  void ConnectionRecoverer();

  IedClientError Connect() override;

  IedConnection GetRunningConn() override;
  std::string GetRunningIP() override;
  bool available();
  IedClientError SafeProbeRead() override; // 在 RunningConn 上做一次带串行锁+短超时的安全读，探活/激活复用。
  void Close() override;

  IedConnection GetConnection();
  void SingleConnectionRecoverer();

  bool exit() override;
};
