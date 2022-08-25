#include "iec61850singleconnection.h"

#include <thread>

iec61850Singleconnection::iec61850Singleconnection() {
  this->terminalflag = true;
  ConnA = IedConnection_create();
}

iec61850Singleconnection::~iec61850Singleconnection() {}

bool iec61850Singleconnection::exit() {
  IedConnection_close(ConnA);
  std::cout << "iec61850 connection exit" << std::endl;
  setTerminalFlag(false);
  // 等待结束
  if (TcpRecoverer.joinable()) TcpRecoverer.join();
  IedConnection_destroy(ConnA);
  return true;
}

// TODO: 负责重新连接
void SingleConnectionRecoverer(iec61850Singleconnection *c, const char *ip1, int port) {
  IedClientError err;
  bool reconnected;
  while (1) {
    reconnected = false;
    {
      std::unique_lock<std::mutex> lock(c->mu_cv);
      c->cv.wait_for(lock, std::chrono::seconds(1));
      if (c->getTerminalFlag() == 0) {
        std::cout << "ConnectionRecoverer exit" << std::endl;
        return;
      }
    }
    if (c->is_close == 1) return;
    // IedConnection_close
    while (IedConnection_getState(c->ConnA) != IED_STATE_CONNECTED) {
      IedConnection_connect(c->ConnA, &err, ip1, port);
      reconnected = true;
    }
    if (reconnected) {
      {
        std::unique_lock<std::mutex> cv_lock(c->mu_cv);
        c->cv.notify_all();
      }
    }
  }
}

IedClientError iec61850Singleconnection::Connect(std::string ip1, std::string ip2, int port) {
  IedClientError err;
  IPA = ip1;
  IPB = ip2;
  this->port = port;
  std::cout << "ip1:" << IPA.c_str() << " " << port << std::endl;
  {
    std::lock_guard<std::mutex> lg(mu);
    IedConnection_connect(ConnA, &err, IPA.c_str(), port);
  }

  if (err != IED_ERROR_OK) {
    return err;
  }
  this->TcpRecoverer = std::thread(SingleConnectionRecoverer, this, IPA.c_str(), port);
  RunningConn = ConnA;
  RunningIP = IPA;
  RunningNetwork = NetworkIndex::A;
  return IED_ERROR_OK;
}

void iec61850Singleconnection::Close() {
  is_close = 1;
  if (TcpRecoverer.joinable()) TcpRecoverer.join();
  IedConnection_close(ConnA);
}

IedConnection iec61850Singleconnection::GetConnection() {
  std::lock_guard<std::mutex> lg(mu);
  return this->RunningConn;
}

IedConnection iec61850Singleconnection::GetRunningConn() {
  std::lock_guard<std::mutex> lg(mu);
  return this->RunningConn;
}

std::string iec61850Singleconnection::GetRunningIP() {
  std::lock_guard<std::mutex> lg(mu);
  return this->RunningIP;
}

NetworkIndex iec61850Singleconnection::GetNetworkIndex() {
  std::lock_guard<std::mutex> lg(mu);
  return RunningNetwork;
}

void iec61850Singleconnection::setTerminalFlag(bool i) {
  {
    std::lock_guard<std::mutex> guard(mu_terminalflag);
    terminalflag = i;
  }
  {
    std::lock_guard<std::mutex> guard_mu(mu_cv);
    cv.notify_all();
  }
}

bool iec61850Singleconnection::getTerminalFlag() {
  std::lock_guard<std::mutex> guard(mu_terminalflag);
  return terminalflag;
}
