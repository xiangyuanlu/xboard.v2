
#ifndef LIBIEC61850_IEC61850SINGLECONNECTION_H
#define LIBIEC61850_IEC61850SINGLECONNECTION_H

#include <pthread.h>

#include <condition_variable>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include "libiec61850/hal_thread.h"
#include "iec61850Interface.h"
#include "libiec61850/iec61850_client.h"

class iec61850Singleconnection : public iec61850::IConnection {
  public:
  std::mutex mu;                        //保护 running conn
  IedConnection RunningConn = nullptr;  // 这个其实是指针
  std::string RunningIP;
  NetworkIndex RunningNetwork;  // network A: 0 ; network B: 1
  IedConnection ConnA = nullptr;

  //   std::thread TcpAliveKeeper;
  std::thread TcpRecoverer;

  std::mutex mu_terminalflag;
  bool terminalflag = 1;

  void setTerminalFlag(bool i);
  bool getTerminalFlag();

  iec61850Singleconnection();
  ~iec61850Singleconnection();

  void ConnectionRecoverer();

  IedClientError Connect(std::string ip1, std::string ip2, int port);

  IedConnection GetRunningConn() override;
  std::string GetRunningIP() override;
  NetworkIndex GetNetworkIndex() override;
  bool available() { return (IedConnection_getState(this->GetRunningConn()) == IED_STATE_CONNECTED); }

  void Close() override;

  IedConnection GetConnection();

  bool exit() override;
};
#endif