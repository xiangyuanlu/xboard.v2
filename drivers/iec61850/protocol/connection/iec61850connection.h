//
// Created by QT-20210609 on 2022/4/18.
//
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

class IEC61850connection : public iec61850::IConnection {
 public:
  std::mutex mu;                        //保护 running conn
  IedConnection RunningConn = nullptr;  // 这个其实是指针
  int64_t lastTime = 0;                 //上一次执行读的时间；

  IedConnection ConnA;
  IedConnection ConnB;
  std::string RunningIP;
  NetworkIndex RunningNetwork;  // network A: 0 ; network B: 1

  std::thread TcpAliveKeeper;
  std::mutex statMu;
  bool netstate = false;

  std::mutex mu_terminalflag;
  bool terminalflag = 1;
  void setTerminalFlag(bool i);
  bool getTerminalFlag();

  IEC61850connection(std::shared_ptr<NetParam> net);
  ~IEC61850connection();
  int64_t getMillisecondTimeNow();

  IedClientError Connect() override;

  IedConnection GetRunningConn() override;
  std::string GetRunningIP() override;
  NetworkIndex GetNetworkIndex();
  bool available();
  bool netOk();
  void Close() override;

  IedConnection GetConnection();
  IedClientError SafeProbeRead() override; // 在 RunningConn 上做一次带串行锁+短超时的安全读，探活/激活复用。
  void ConnectionListen();

  bool exit() override;
};
