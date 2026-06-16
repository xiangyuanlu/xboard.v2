#include "iec61850singleconnection.h"

#include <thread>

#include "../iec61850_board.h"

IEC61850Singleconnection::IEC61850Singleconnection(std::shared_ptr<NetParam> net) {
  this->terminalflag = true;
  ConnA = IedConnection_create();
  netParam = net;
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
  int tryNum;
  auto temModel = model_.lock();
  if (temModel == nullptr) return;
  auto temBoard = temModel->board.lock();
  if (temBoard == nullptr) return;
  while (1) {
    {
      auto iter = temModel->businessPool.find("reportPool");
      if (iter != temModel->businessPool.end()) {
        auto reportpool = std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
        //报告业务没起来则拉起，部分报告使能失败由业务线程自己拉起
        if (!reportpool->isRun()) reportpool->restart();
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
    bool isConnected = true;
    bool recoverFlag = false;
    //连接断开切换状态
    if (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED) {
      tryNum = 0;
      while (tryNum < 2) {
        IedClientError err1;
        IedConnection conna;
        conna = IedConnection_create();
        IedConnection_setConnectTimeout(conna, 10000);

        IedConnection_connect(conna, &err1, netParam->IPA.c_str(),
                              netParam->port);

        IedConnection_close(conna);
        IedConnection_destroy(conna);
        conna = nullptr;
        if (err1 != IedClientError::IED_ERROR_OK) {
          tryNum++;
          Info("ip1: {} ,port:{} connect failCnt {}", netParam->IPA,
               netParam->port, tryNum);
        } else {
          tryNum = 0;
          Info("ip1: {} ,port:{} connect Success {}", netParam->IPA,
               netParam->port, tryNum);
        }
        if (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED) {
          //连接断开，尝试重连
          IedConnection_connect(this->ConnA, &err, netParam->IPA.c_str(),
                                netParam->port);
        }
        // 这种做法是在退出时及时响应
        if (this->getTerminalFlag() == false) {
          Info("board connection exit");
          return;
        }

        //判断连接是否被关闭
        if (this->is_close == 1) {
          Info("board {} connection is_close", temBoard->board_info_->resource_id);
          return;
        }
        {
          auto iter = temModel->businessPool.find("reportPool");
          if (iter != temModel->businessPool.end()) {
            auto reportpool =
                std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
            //报告业务没起来则拉起，部分报告使能失败由业务线程自己拉起
            if (!reportpool->isRun()) {
              reportpool->restart();
              Info("board {} reportpool restart", temBoard->board_info_->resource_id);
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1000));
          }
        }
        if (IedConnection_getState(this->ConnA) == IED_STATE_CONNECTED) {
          recoverFlag = true;
          break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1000));
      }
      if (recoverFlag) {
        continue;
      }
      Info("happen interrupt tryNum {}", tryNum);
      temBoard->status_.virDevInterrupt();
      isConnected = false;
      //切换报告控制块使能状态
      auto iter = temModel->businessPool.find("reportPool");
      if (iter != temModel->businessPool.end()) {
        auto business =
            std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
        if (business != nullptr) business->setEnableStatus(false);
        business->lastTime = 0;
      }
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
      IedConnection_connect(this->ConnA, &err, netParam->IPA.c_str(), netParam->port);
      reconnected = true;
    }

    if ((reconnected) || (isConnected == false)) {
      //通信状态切为正常
      temBoard->status_.virDevNormal();

      for (auto& par : temModel->businessPool) {
        par.second->restart();
      }
    }
  }
}

IedClientError IEC61850Singleconnection::Connect() {
  IedClientError err;

  std::cout << "ip1:" << netParam->IPA.c_str() << " " << netParam->port << std::endl;
  Info("ip1: {} ,port:{} connect", netParam->IPA, netParam->port);
  {
    std::lock_guard<std::mutex> lg(mu);
    IedConnection_connect(ConnA, &err, netParam->IPA.c_str(), netParam->port);
  }

  this->TcpRecoverer =
      std::thread(&IEC61850Singleconnection::ConnectionRecoverer, this);
  RunningConn = ConnA;
  RunningIP = netParam->IPA;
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

// 在 RunningConn 上做一次带串行锁+短超时的安全读，探活/激活复用。^M
IedClientError IEC61850Singleconnection::SafeProbeRead() {
    std::string ref;
    eFunctionalConstraint fc;
    {
      std::lock_guard<std::mutex> lg(probeMu_);
      if (!probeReady_.load())
      {
        return IED_ERROR_UNKNOWN; // 探活点未就绪
      }
      ref = probeRef_;
      fc = probeFc_;
    }
  
    std::lock_guard<std::recursive_mutex> cg(connCallMu_); // 串行化连接调用
    IedConnection conn = GetRunningConn();
    if (conn == nullptr)
    {
      return IED_ERROR_NOT_CONNECTED; // 连接未建立
    }
    IedConnection_setRequestTimeout(conn, 2000);
    IedClientError err;
    MmsValue* v = IedConnection_readObject(conn, &err, ref.c_str(), fc);
    if (v)
    {
      MmsValue_delete(v);
    }
    return err;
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
