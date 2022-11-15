//
// Created by QT-20210609 on 2022/4/18.
//

#include "iec61850connection.h"

#include <thread>

#include "../iec61850_board.h"
#include "iec61850model.h"

IEC61850connection::IEC61850connection() {
  this->terminalflag = true;
  ConnA = IedConnection_create();
  ConnB = IedConnection_create();
}

IEC61850connection::~IEC61850connection() {}

bool IEC61850connection::exit() {
  IedConnection_close(ConnA);
  IedConnection_close(ConnB);
  std::cout << "iec61850 connection exit" << std::endl;
  setTerminalFlag(false);
  RunningConn = nullptr;
  // 等待结束
  if (TcpAliveKeeper.joinable()) TcpAliveKeeper.join();
  // if (TcpRecoverer.joinable()) TcpRecoverer.join();
  IedConnection_destroy(ConnA);
  IedConnection_destroy(ConnB);
  return true;
}

// TODO: 负责重新连接
void IEC61850connection::ConnectionRecoverer() {
  IedClientError err;
  while (1) {
    {
      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      std::unique_lock<std::mutex> lock(this->mu_cv);
      // this->cv.wait_for(lock, std::chrono::seconds(1));
      if (this->getTerminalFlag() == false) {
        std::cout << "ConnectionRecoverer exit" << std::endl;
        return;
      }
    }
    if (this->is_close == 1) return;
    // IedConnection_close
    IedConnection_getFileDirectoryEx(ConnA, &err, NULL, NULL, NULL);
    if (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED ||
        err != IED_ERROR_OK) {
      IedConnection_connect(this->ConnA, &err, IPA.c_str(), port);
    }
    IedConnection_getFileDirectoryEx(ConnB, &err, NULL, NULL, NULL);
    if (IedConnection_getState(this->ConnB) != IED_STATE_CONNECTED ||
        err != IED_ERROR_OK) {
      IedConnection_connect(this->ConnB, &err, IPB.c_str(), port);
    }
  }
}

void IEC61850connection::ConnectionListen() {
  bool flag;
  IedClientError err;
  while (1) {
    // 1. 隔1秒检查一次state
    while (available() == true &&
           IedConnection_getState(this->GetConnection()) ==
               IED_STATE_CONNECTED) {
      auto iter = this->model_.lock().get()->businessPool.find("reportPool");
      if (iter != this->model_.lock().get()->businessPool.end()) {
        auto reportpool =
            std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
        if (!reportpool->run) reportpool->restart();
        std::this_thread::sleep_for(std::chrono::milliseconds(2000));
      }

      std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      std::unique_lock<std::mutex> lock(this->mu_cv);
      int64_t timeNow = getMillisecondTimeNow();

      MmsError mmsError;
      if (timeNow - lastTime > 50000) {
        MmsConnection_getDomainNames(IedConnection_getMmsConnection(ConnA),
                                     &mmsError);
        if (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED ||
            mmsError != MMS_ERROR_NONE) {
          IedConnection_connect(this->ConnA, &err, IPA.c_str(), port);
        }
        MmsConnection_getDomainNames(IedConnection_getMmsConnection(ConnB),
                                     &mmsError);
        if (IedConnection_getState(this->ConnB) != IED_STATE_CONNECTED ||
            mmsError != MMS_ERROR_NONE) {
          IedConnection_connect(this->ConnB, &err, IPB.c_str(), port);
        }
        lastTime = timeNow;
      }

      // 这种做法是在退出时及时响应
      if (this->getTerminalFlag() == false) {
        std::cout << "connection exit" << std::endl;
        Info("board {} connection exit",
             model_.lock().get()->board->board_info_->resource_id);
        return;
      }

      //判断连接是否被关闭
      if (this->is_close == 1) return;
    }

    if (this->is_close == 1) return;

    // 此时已经出现原网络不可用的情况
    // 更改设备状态为通信中断
    this->model_.lock().get()->board->status_.virDevInterrupt();
    auto iec61850_board =
        static_cast<IEC61850Board*>(this->model_.lock().get()->board);
    iec61850_board->iec61850status_ = XbrotherStatus::CommunicationError;
    // auto repotBusiness = std::dynamic_pointer_cast<IEC61850reportpool>(
    //     model_.lock().get()->businessPool["reportPool"]);
    // repotBusiness->PushCommunicationError(XbrotherStatus::CommunicationError);
    // auto readBusiness = std::dynamic_pointer_cast<IEC61850reader>(
    //     model_.lock().get()->businessPool["reader"]);
    // readBusiness->PushCommunicationError(XbrotherStatus::CommunicationError);
    // 2.查看哪个网络是可用的

    {
      std::unique_lock<std::mutex> lock(this->mu);
      while (1) {
        // std::cout << "设备状态：  "
        //           << this->model_.lock().get()->board->status_.Value()
        //           << std::endl;
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        std::unique_lock<std::mutex> cv_lock(this->mu_cv);
        // this->cv.wait_for(cv_lock, std::chrono::milliseconds(300));
        if (this->terminalflag == 0) {
          std::cout << "connection exit" << std::endl;
          return;
        }
        //处于恢复过程也要判断是否被主动关闭
        if (this->is_close == 1) return;

        if (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED) {
          IedConnection_connect(this->ConnA, &err, IPA.c_str(), port);
        }
        if (IedConnection_getState(this->ConnB) != IED_STATE_CONNECTED) {
          IedConnection_connect(this->ConnB, &err, IPB.c_str(), port);
        }

        // 判断是否有连接上的网络
        if (IedConnection_getState(this->ConnA) == IED_STATE_CONNECTED) {
          flag = 0;
          break;
        }
        if (IedConnection_getState(this->ConnB) == IED_STATE_CONNECTED) {
          flag = 1;
          break;
        }
      }

      // 设置running的网络
      if (flag == 0) {
        this->RunningConn = this->ConnA;
        this->RunningIP = this->IPA;
        this->RunningNetwork = NetworkIndex::A;
        std::cout << "change to ethernet A" << std::endl;
        Info("net change to ethernet A");
      } else {
        this->RunningConn = this->ConnB;
        this->RunningIP = this->IPB;
        this->RunningNetwork = NetworkIndex::B;
        std::cout << "change to ethernet B" << std::endl;
        Info("net change to ethernet B ");
      }
    }

    //通信状态切为正常
    iec61850_board->iec61850status_ = XbrotherStatus::Normal;
    bool businessStatus = false;
    for (uint i = 0; i < 1; i++) {
      for (auto& par : this->model_.lock().get()->businessPool) {
        if (!par.second->restart()) businessStatus = false;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(3000));
    }

    // 3.换网完成，通知变量(重连和换网都会触发)
    // {
    //   std::unique_lock<std::mutex> cv_lock(this->mu_cv);
    //   this->cv.notify_all();
    // }
  }
}

IedClientError IEC61850connection::Connect(const std::string& ip1,
                                           const std::string& ip2, int port) {
  IedClientError err1;
  IedClientError err2;
  IPA = ip1;
  this->port = port;
  std::cout << "ip1:" << IPA.c_str() << " " << port << std::endl;
  IedConnection_connect(ConnA, &err1, IPA.c_str(), port);

  IPB = ip2;
  std::cout << "ip2:" << IPB.c_str() << " " << port << std::endl;
  IedConnection_connect(ConnB, &err2, IPB.c_str(), port);

  RunningIP = ip1;
  RunningNetwork = NetworkIndex::A;
  RunningConn = ConnA;
  is_close = 0;

  std::cout << "connect status: "
            << IedConnection_getState(this->GetRunningConn()) << std::endl;

  TcpAliveKeeper = std::thread(&IEC61850connection::ConnectionListen, this);
  // TcpRecoverer = std::thread(&IEC61850connection::ConnectionRecoverer, this);

  if (err1 != IED_ERROR_OK && err2 != IED_ERROR_OK) {
    // RunningConn = nullptr;
    return err1;
    Error("board {} connect failed!",
          model_.lock().get()->board->board_info_->resource_id);
  }

  return IED_ERROR_OK;
}

void IEC61850connection::Close() {
  is_close = 1;
  if (TcpAliveKeeper.joinable()) TcpAliveKeeper.join();
  // if (TcpRecoverer.joinable()) TcpRecoverer.join();
  RunningConn = nullptr;
  IedConnection_close(ConnA);
  IedConnection_close(ConnB);
  Info("board {} stop collect ,close connect",
       model_.lock().get()->board->board_info_->resource_id);
  // auto repotBusiness = std::dynamic_pointer_cast<IEC61850reportpool>(
  //     model_.lock().get()->businessPool["reportPool"]);
  // repotBusiness->PushCommunicationError(XbrotherStatus::CommunicationError);
  // auto readBusiness = std::dynamic_pointer_cast<IEC61850reader>(
  //     model_.lock().get()->businessPool["reader"]);
  // readBusiness->PushCommunicationError(XbrotherStatus::CommunicationError);
}

IedConnection IEC61850connection::GetConnection() {
  std::lock_guard<std::mutex> lg(mu);
  return RunningConn;
}

IedConnection IEC61850connection::GetRunningConn() {
  // std::lock_guard<std::mutex> lg(mu);
  return RunningConn;
}

std::string IEC61850connection::GetRunningIP() {
  std::lock_guard<std::mutex> lg(mu);
  return RunningIP;
}

NetworkIndex IEC61850connection::GetNetworkIndex() {
  std::lock_guard<std::mutex> lg(mu);
  return this->RunningNetwork;
}

void IEC61850connection::setTerminalFlag(bool i) {
  {
    std::lock_guard<std::mutex> guard(mu_terminalflag);
    terminalflag = i;
  }
}

bool IEC61850connection::getTerminalFlag() {
  std::lock_guard<std::mutex> guard(mu_terminalflag);
  return terminalflag;
}

int64_t IEC61850connection::getMillisecondTimeNow() {
  std::chrono::time_point<std::chrono::system_clock, std::chrono::milliseconds>
      tp = std::chrono::time_point_cast<std::chrono::milliseconds>(
          std::chrono::system_clock::now());
  auto tmp = std::chrono::duration_cast<std::chrono::milliseconds>(
      tp.time_since_epoch());
  return tmp.count();
}