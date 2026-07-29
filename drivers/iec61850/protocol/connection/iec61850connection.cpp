//
// Created by QT-20210609 on 2022/4/18.
//

#include "iec61850connection.h"

#include <thread>

#include "../iec61850_board.h"
#include "iec61850model.h"

IEC61850connection::IEC61850connection(std::shared_ptr<NetParam> net) {
  this->terminalflag = true;
  this->RunningNetwork = NetworkIndex::unKnown;
  ConnA = IedConnection_create();
  ConnB = IedConnection_create();
  netParam = net;
}

IEC61850connection::~IEC61850connection() {
  is_close = 1;
  setTerminalFlag(false);
  RunningConn = nullptr;
  // 等待结束
  if (TcpAliveKeeper.joinable()) TcpAliveKeeper.join();
  if (ConnA != nullptr) {
    IedConnection_close(ConnA);
    IedConnection_destroy(ConnA);
    ConnA = nullptr;
  }
  if (ConnB != nullptr) {
    IedConnection_close(ConnB);
    IedConnection_destroy(ConnB);
    ConnB = nullptr;
  }
  Info("iec61850 connection exit");
}

bool IEC61850connection::exit() {
  is_close = 1;
  setTerminalFlag(false);
  RunningConn = nullptr;
  // 等待结束
  if (TcpAliveKeeper.joinable()) TcpAliveKeeper.join();
  if (ConnA != nullptr) {
    IedConnection_close(ConnA);
    IedConnection_destroy(ConnA);
    ConnA = nullptr;
  }
  if (ConnB != nullptr) {
    IedConnection_close(ConnB);
    IedConnection_destroy(ConnB);
    ConnB = nullptr;
  }
  Info("iec61850 connection exit");
  return true;
}

// TODO: 负责重新连接
// void IEC61850connection::ConnectionRecoverer() {
//   IedClientError err;
//   while (1) {
//     {
//       std::this_thread::sleep_for(std::chrono::milliseconds(1000));
//       std::unique_lock<std::mutex> lock(this->mu_cv);
//       // this->cv.wait_for(lock, std::chrono::seconds(1));
//       if (this->getTerminalFlag() == false) {
//         std::cout << "ConnectionRecoverer exit" << std::endl;
//         return;
//       }
//     }
//     if (this->is_close == 1) return;
//     // IedConnection_close
//     IedConnection_getFileDirectoryEx(ConnA, &err, NULL, NULL, NULL);
//     if (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED ||
//         err != IED_ERROR_OK) {
//       IedConnection_connect(this->ConnA, &err, IPA.c_str(), port);
//     }
//     IedConnection_getFileDirectoryEx(ConnB, &err, NULL, NULL, NULL);
//     if (IedConnection_getState(this->ConnB) != IED_STATE_CONNECTED ||
//         err != IED_ERROR_OK) {
//       IedConnection_connect(this->ConnB, &err, IPB.c_str(), port);
//     }
//   }
// }

bool IEC61850connection::netOk() {
  std::unique_lock<std::mutex> lock(this->statMu);
  return netstate;
}

void IEC61850connection::ConnectionListen() {
  bool flag;
  IedClientError err;
  int64_t lastProbeTime = 0;
  while (1) {
    auto temModel = model_.lock();
    if (temModel == nullptr) {
      Error("model is null");
      return;
    }
    auto temBoard = temModel->board.lock();
    if (temBoard == nullptr) {
      Error("board is null");
      return;
    }
    // 1. 隔1秒检查一次state
    while (available() == true &&
           ((IedConnection_getState(this->GetConnection()) ==
            IED_STATE_CONNECTED))) {
      // 测试
      {
        IedClientError err1;
        IedConnection conna;
        conna = IedConnection_create();
        IedConnection_setConnectTimeout(conna, 2000);

        IedConnection_connect(conna, &err1, netParam->IPA.c_str(), netParam->port);

        IedConnection_close(conna);
        IedConnection_destroy(conna);
        conna = nullptr;
        // 添加延迟确认机制
        if (err1 != IedClientError::IED_ERROR_OK) {
          Debug("test failed host {}", netParam->IPA);
          std::unique_lock<std::mutex> lock(this->statMu);
          netstate = false;
        } else {
          Debug("test success host {}", netParam->IPA);
          std::unique_lock<std::mutex> lock(this->statMu);
          netstate = true;
        }
      }
      auto iter = temModel->businessPool.find("reportPool");
      if (iter != temModel->businessPool.end()) {
        auto reportpool =
            std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);

        if (reportpool != nullptr && !reportpool->isRun()) {
          reportpool->restart();
          Info("report restart");
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
      }

      std::this_thread::sleep_for(std::chrono::milliseconds(500));

      int64_t timeNow = getMillisecondTimeNow();
      MmsError mmsError;
      if (timeNow - lastTime > 100) {
        MmsConnection_getDomainNames(IedConnection_getMmsConnection(ConnA),
                                     &mmsError);
        if (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED ||
            mmsError != MMS_ERROR_NONE) {
          IedConnection_connect(this->ConnA, &err, netParam->IPA.c_str(), netParam->port);
        }
        MmsConnection_getDomainNames(IedConnection_getMmsConnection(ConnB),
                                     &mmsError);
        if (IedConnection_getState(this->ConnB) != IED_STATE_CONNECTED ||
            mmsError != MMS_ERROR_NONE) {
          IedConnection_connect(this->ConnB, &err, netParam->IPB.c_str(), netParam->port);
        }
        lastTime = timeNow;
      }

      const int64_t probeTime =
          std::chrono::duration_cast<std::chrono::milliseconds>(
              std::chrono::steady_clock::now().time_since_epoch())
              .count();
      if (probeReplace_.load() && probeReady_.load() &&
          probeTime - lastProbeTime > 50000) {
        lastProbeTime = probeTime;
        IedClientError probeError = SafeProbeRead();
        if (probeError != IED_ERROR_OK) {
          Warn("board {} IEC61850 periodic probe failed: {}",
               temBoard->board_info_->resource_id,
               static_cast<int>(probeError));
        }
      }

      // 这种做法是在退出时及时响应
      if (this->getTerminalFlag() == false) {
        Info("board connection exit");
        return;
      }

      //判断连接是否被关闭
      if (this->is_close == 1) return;
    }

    {
      std::unique_lock<std::mutex> lock(this->statMu);
      netstate = false;
    }

    if (this->is_close == 1) return;

    // 此时已经出现原网络不可用的情况
    // 更改设备状态为通信中断
    temBoard->status_.virDevInterrupt();
    auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);
    // if (iec61850_board != nullptr)
    //   iec61850_board->iec61850status_ = XbrotherStatus::CommunicationError;

    //切换报告控制块的使能状态
    auto iter = temModel->businessPool.find("reportPool");
    if (iter != temModel->businessPool.end()) {
      auto business =
          std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
      if (business != nullptr)
      {
        business->setEnableStatus(false);
        business->lastTime = 0;
      }

    }

    // 2.查看哪个网络是可用的
    {
      std::unique_lock<std::mutex> lock(this->mu);
      while (1) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        if (this->terminalflag == 0) {
          return;
        }
        //处于恢复过程也要判断是否被主动关闭
        if (this->is_close == 1) return;

        if (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED) {
          IedConnection_connect(this->ConnA, &err, netParam->IPA.c_str(), netParam->port);
        }
        if (IedConnection_getState(this->ConnB) != IED_STATE_CONNECTED) {
          IedConnection_connect(this->ConnB, &err, netParam->IPB.c_str(), netParam->port);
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

      {
        std::unique_lock<std::mutex> lock(this->statMu);
        netstate = true;
      }

      // 设置running的网络
      if (flag == 0) {
        this->RunningConn = this->ConnA;
        this->RunningIP = this->netParam->IPA;
        this->RunningNetwork = NetworkIndex::A;
        std::cout << "change to ethernet A" << std::endl;
        Info("net change to ethernet A");
      } else {
        this->RunningConn = this->ConnB;
        this->RunningIP = this->netParam->IPB;
        this->RunningNetwork = NetworkIndex::B;
        std::cout << "change to ethernet B" << std::endl;
        Info("net change to ethernet B ");
      }
    }

    //通信状态切为正常
    temBoard->status_.virDevNormal();

    for (auto& par : this->model_.lock().get()->businessPool) {
      par.second->restart();
    }
  }
}

IedClientError IEC61850connection::Connect() {
  IedClientError err1;
  IedClientError err2;
  Info("IPA {} port {} connecting", netParam->IPA, netParam->port);
  IedConnection_connect(ConnA, &err1, netParam->IPA.c_str(), netParam->port);

  Info("IPB {} port {} connecting", netParam->IPB, netParam->port);
  IedConnection_connect(ConnB, &err2, netParam->IPB.c_str(), netParam->port);

  RunningIP = netParam->IPA;
  RunningNetwork = NetworkIndex::A;
  RunningConn = ConnA;
  is_close = 0;

  TcpAliveKeeper = std::thread(&IEC61850connection::ConnectionListen, this);

  auto temBoard = model_.lock()->board.lock();
  if (err1 != IED_ERROR_OK && err2 != IED_ERROR_OK) {
    if (temBoard != nullptr)
      Error("board {} connect failed!", temBoard->board_info_->resource_id);
    else
      Error("board connect failed!");
    return err1;
  }
  {
    std::unique_lock<std::mutex> lock(this->statMu);
    netstate = true;
  }
  return IED_ERROR_OK;
}

bool IEC61850connection::available() {
  if (this->GetRunningConn() == nullptr) return false;
  if (!netOk())
    return false;
  return true;
}

void IEC61850connection::Close() {
  is_close = 1;
  if (TcpAliveKeeper.joinable()) TcpAliveKeeper.join();

  RunningConn = nullptr;
  IedConnection_close(ConnA);
  IedConnection_close(ConnB);
  Info("board stop collect ,close connect");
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
