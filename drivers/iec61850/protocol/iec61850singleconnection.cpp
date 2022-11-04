#include "iec61850singleconnection.h"

#include <thread>

#include "../iec61850_board.h"

IEC61850Singleconnection::IEC61850Singleconnection() {
  this->terminalflag = true;
  ConnA = IedConnection_create();
}

IEC61850Singleconnection::~IEC61850Singleconnection() {}

bool IEC61850Singleconnection::exit() {
  IedConnection_close(ConnA);
  std::cout << "iec61850 connection exit" << std::endl;
  setTerminalFlag(false);
  RunningConn = nullptr;
  // 等待结束
  if (TcpRecoverer.joinable()) TcpRecoverer.join();
  IedConnection_destroy(ConnA);
  return true;
}

// TODO: 负责重新连接
void IEC61850Singleconnection::ConnectionRecoverer() {
  IedClientError err;
  bool reconnected;
  while (1) {
    reconnected = false;
    {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      std::unique_lock<std::mutex> lock(this->mu_cv);
      // this->cv.wait_for(lock, std::chrono::seconds(1));
      if (this->getTerminalFlag() == false) {
        std::cout << "ConnectionRecoverer exit" << std::endl;
        Info("board {} connection exit",
             model_.lock().get()->board->board_info_->resource_id);
        return;
      }
    }
    if (this->is_close == 1) return;

    auto iec61850_board =
        static_cast<IEC61850Board*>(this->model_.lock().get()->board);

    //连接断开切换状态
    if (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED) {
      iec61850_board->iec61850status_ = XbrotherStatus::CommunicationError;
    }

    // 尝试重联
    if (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED) {
      while (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED) {
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        std::cout << "single connection  status:"
                  << IedConnection_getState(this->ConnA) << std::endl;
        //处于恢复过程也要判断是否被主动关闭
        if (this->is_close == 1) return;
        if (this->getTerminalFlag() == false) {
          std::cout << "ConnectionRecoverer exit" << std::endl;
          return;
        }
        IedConnection_connect(this->ConnA, &err, IPA.c_str(), port);
      }
      reconnected = true;

      //通信状态切为正常
      iec61850_board->iec61850status_ = XbrotherStatus::Normal;

      //重启业务
      for (auto& par : this->model_.lock().get()->businessPool) {
        par.second->restart();
      }
    }
    while (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED) {
      std::cout << "single connection  status:"
                << IedConnection_getState(this->ConnA) << std::endl;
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
      iec61850_board->iec61850status_ = XbrotherStatus::Normal;

      //重启业务
      for (auto& par : this->model_.lock().get()->businessPool) {
        par.second->restart();
      }

      // {
      //   std::unique_lock<std::mutex> cv_lock(this->mu_cv);
      //   this->cv.notify_all();
      // }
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
  RunningNetwork = NetworkIndex::A;
  is_close = 0;

  if (err != IED_ERROR_OK) {
    return err;
    Error("board {} connect failed!",
          model_.lock().get()->board->board_info_->resource_id);
  }

  return IED_ERROR_OK;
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

NetworkIndex IEC61850Singleconnection::GetNetworkIndex() {
  std::lock_guard<std::mutex> lg(mu);
  return RunningNetwork;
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
