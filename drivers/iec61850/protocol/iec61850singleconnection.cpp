#include "iec61850singleconnection.h"

#include <thread>

#include "../iec61850_board.h"

IEC61850Singleconnection::IEC61850Singleconnection() {
  this->terminalflag = true;
  ConnA = IedConnection_create();
}

IEC61850Singleconnection::~IEC61850Singleconnection() {
  setTerminalFlag(false);
  is_close = 1;
  RunningConn = nullptr;
  // 等待结束
  if (TcpRecoverer.joinable()) TcpRecoverer.join();
  if (ConnA != nullptr) {
    IedConnection_close(ConnA);
    IedConnection_destroy(ConnA);
    ConnA = nullptr;
  }
  Info("iec61850 connection exit");
}

bool IEC61850Singleconnection::exit() {
  setTerminalFlag(false);
  is_close = 1;
  RunningConn = nullptr;
  // 等待结束
  if (TcpRecoverer.joinable()) TcpRecoverer.join();
  if (ConnA != nullptr) {
    IedConnection_close(ConnA);
    IedConnection_destroy(ConnA);
    ConnA = nullptr;
  }
  Info("iec61850 connection exit");
  return true;
}

// TODO: 负责重新连接
void IEC61850Singleconnection::ConnectionRecoverer() {
  IedClientError err;
  bool reconnected;
  auto temModel = model_.lock();
  if (temModel == nullptr) return;
  auto temBoard = temModel->board.lock();
  if (temBoard == nullptr) return;
  while (1) {
    {
      auto iter = temModel->businessPool.find("reportPool");
      auto reportpool =
          std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
      if (iter != temModel->businessPool.end() && reportpool != nullptr) {
        if (!reportpool->run)
          reportpool->restart();
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      }
    }

    reconnected = false;
    {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      std::unique_lock<std::mutex> lock(this->mu_cv);

      if (this->getTerminalFlag() == false) {
        std::cout << "ConnectionRecoverer exit" << std::endl;
        Info("board {} connection exit",
             temBoard->board_info_->resource_id);
        return;
      }
    }
    if (this->is_close == 1) return;

    auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);

    //连接断开切换状态
    if (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED) {
      temBoard->status_.virDevInterrupt();
    }

    // 尝试重联
    while (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED) {
      std::this_thread::sleep_for(std::chrono::milliseconds(300));
      //处于恢复过程也要判断是否被主动关闭
      if (this->is_close == 1) return;
      if (this->getTerminalFlag() == false) {
        std::cout << "ConnectionRecoverer exit" << std::endl;
        return;
      }
      //连接断开，尝试重连
      IedConnection_connect(this->ConnA, &err, IPA.c_str(), port);
      reconnected = true;
    }

    if (reconnected) {
      //通信状态切为正常
      temBoard->status_.StartCollect();

      for (auto& par : temModel->businessPool) {
        par.second->restart();
      }
    }
  }
}

IedClientError IEC61850Singleconnection::Connect(const std::string& ip1,
                                                 const std::string& ip2,
                                                 int port) {
  IedClientError err;
  IPA = ip1;
  IPB = ip2;
  this->port = port;
  std::cout << "ip1:" << IPA.c_str() << " " << port << std::endl;
  {
    std::lock_guard<std::mutex> lg(mu);
    IedConnection_connect(ConnA, &err, IPA.c_str(), port);
  }

  this->TcpRecoverer =
      std::thread(&IEC61850Singleconnection::ConnectionRecoverer, this);
  RunningConn = ConnA;
  RunningIP = IPA;
  is_close = 0;

  auto temBoard = model_.lock()->board.lock();
  if (err != IED_ERROR_OK) {
    if (temBoard != nullptr)
      Error("board {} connect failed!", temBoard->board_info_->resource_id);
    else
      Error("board connect failed!");
    return err;
  }

  return IED_ERROR_OK;
}

bool IEC61850Singleconnection::available() {
  if (this->GetRunningConn() == nullptr) return false;
  if (IedConnection_getState(this->GetRunningConn()) != IED_STATE_CONNECTED)
    return false;
  return true;
}

void IEC61850Singleconnection::Close() {
  is_close = 1;
  if (TcpRecoverer.joinable()) TcpRecoverer.join();
  IedConnection_close(ConnA);
}

IedConnection IEC61850Singleconnection::GetConnection() {
  std::lock_guard<std::mutex> lg(mu);
  return this->RunningConn;
}

IedConnection IEC61850Singleconnection::GetRunningConn() {
  std::lock_guard<std::mutex> lg(mu);
  return this->RunningConn;
}

std::string IEC61850Singleconnection::GetRunningIP() {
  std::lock_guard<std::mutex> lg(mu);
  return this->RunningIP;
}

void IEC61850Singleconnection::setTerminalFlag(bool i) {
  {
    std::lock_guard<std::mutex> guard(mu_terminalflag);
    terminalflag = i;
  }
  // {
  //   std::lock_guard<std::mutex> guard_mu(mu_cv);
  //   cv.notify_all();
  // }
}

bool IEC61850Singleconnection::getTerminalFlag() {
  std::lock_guard<std::mutex> guard(mu_terminalflag);
  return terminalflag;
}
