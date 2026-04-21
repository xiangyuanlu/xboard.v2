//
// Created by QT-20210609 on 2022/4/18.
//

#include "iec61850connection.h"

#include <thread>

#include "../iec61850_board.h"
#include "iec61850model.h"

namespace {
// ======= 链路故障快速上报的调参（最小侵入版） =======
// libiec61850 默认：request timeout 5s、connect timeout 10s、TCP keepalive 5+2+2s。
// 拔网线场景下，真正拖慢 virDevInterrupt() 的是：
//   (1) MmsConnection_getDomainNames 走默认 5s 请求超时；
//   (2) IedConnection_connect 走默认 10s 连接超时；
//   (3) while 判据是"单次心跳失败就跳出"导致每轮都进 10s 重连路径。
// 这里把三件事同时拧紧：
// 目标：在 A/B 两条链路同时断的最坏情况下，virDevInterrupt() 在 3~5s 内触发。
//   worst case ≈ (req A + req B) + sleep + (req A + req B)
//              ≈ (1 + 1) + 0.5 + (1 + 1) ≈ 4.5s
// 注意不要把 request timeout 设得比"对端 IED 正常响应时间 + 抖动冗余"还小，
// 否则稳态会间歇误报。工业 IED 在稳定网络下 getDomainNames 常在 < 200ms。
constexpr uint32_t kIec61850RequestTimeoutMs = 1000;  // 心跳/业务请求最长阻塞
constexpr uint32_t kIec61850ConnectTimeoutMs = 2000;  // 单次重连最长阻塞
constexpr int kIec61850HeartbeatIntervalMs = 500;     // 心跳节奏
constexpr int kIec61850MaxHeartbeatFail = 2;          // 连续失败阈值 → virDevInterrupt
}  // namespace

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

    // 心跳循环：
    // - 退出条件 = 底层 state 非 CONNECTED，或连续 kIec61850MaxHeartbeatFail 次心跳失败；
    // - 这里不再每轮都创建临时 IedConnection 做 2s 阻塞探测（旧逻辑里 test connection 每轮 2s 太贵）；
    // - 心跳直接用 ConnA/ConnB 的 MmsConnection_getDomainNames，走 Connect() 设定的 request timeout。
    int heartbeatFailCnt = 0;
    while (IedConnection_getState(this->GetConnection()) ==
               IED_STATE_CONNECTED &&
           heartbeatFailCnt < kIec61850MaxHeartbeatFail) {
      // 顺带拉起 reportpool（原逻辑保留）
      auto iter = temModel->businessPool.find("reportPool");
      if (iter != temModel->businessPool.end()) {
        auto reportpool =
            std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
        if (reportpool != nullptr && !reportpool->isRun()) {
          reportpool->restart();
          Info("report restart");
        }
      }

      // 心跳：对两条链路分别发一次 getDomainNames，任一成功即视为本轮心跳 ok
      MmsError mmsErrorA = MMS_ERROR_NONE;
      MmsError mmsErrorB = MMS_ERROR_NONE;
      MmsConnection_getDomainNames(IedConnection_getMmsConnection(ConnA),
                                   &mmsErrorA);
      MmsConnection_getDomainNames(IedConnection_getMmsConnection(ConnB),
                                   &mmsErrorB);

      const bool aOk = (IedConnection_getState(this->ConnA) ==
                        IED_STATE_CONNECTED) &&
                       (mmsErrorA == MMS_ERROR_NONE);
      const bool bOk = (IedConnection_getState(this->ConnB) ==
                        IED_STATE_CONNECTED) &&
                       (mmsErrorB == MMS_ERROR_NONE);
      const bool connOk = aOk || bOk;

      if (!connOk) {
        ++heartbeatFailCnt;
        Debug(
            "iec61850 heartbeat fail {}/{} mmsA:{} mmsB:{} stateA:{} stateB:{}",
            heartbeatFailCnt, kIec61850MaxHeartbeatFail, (int)mmsErrorA,
            (int)mmsErrorB, (int)IedConnection_getState(this->ConnA),
            (int)IedConnection_getState(this->ConnB));
      } else {
        if (heartbeatFailCnt > 0) {
          Debug("iec61850 heartbeat recovered (was {} fails)",
                heartbeatFailCnt);
        }
        heartbeatFailCnt = 0;
      }

      {
        std::unique_lock<std::mutex> lock(this->statMu);
        netstate = connOk;
      }

      // 单侧心跳 ok 时，也尽量把掉的另一侧捞回来（降到 2s connect timeout，不阻塞状态机）
      if (connOk) {
        if (!aOk &&
            IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED) {
          IedConnection_connect(this->ConnA, &err, netParam->IPA.c_str(),
                                netParam->port);
        }
        if (!bOk &&
            IedConnection_getState(this->ConnB) != IED_STATE_CONNECTED) {
          IedConnection_connect(this->ConnB, &err, netParam->IPB.c_str(),
                                netParam->port);
        }
      }

      lastTime = getMillisecondTimeNow();

      // 退出/关闭检查（在 sleep 之前先判一次，便于关闭时快速响应）
      if (this->getTerminalFlag() == false) {
        Info("board connection exit");
        return;
      }
      if (this->is_close == 1) return;

      std::this_thread::sleep_for(
          std::chrono::milliseconds(kIec61850HeartbeatIntervalMs));
    }

    {
      std::unique_lock<std::mutex> lock(this->statMu);
      netstate = false;
    }

    if (this->is_close == 1) return;

    // 走到这里：连续心跳失败已达阈值，或底层 RunningConn 状态已经不是 CONNECTED
    // 立刻上报设备中断
    Info(
        "iec61850 dual board connection down (heartbeatFail={}), mark "
        "virDevInterrupt",
        heartbeatFailCnt);
    temBoard->status_.virDevInterrupt();
    auto iec61850_board = std::dynamic_pointer_cast<IEC61850Board>(temBoard);
    // if (iec61850_board != nullptr)
    //   iec61850_board->iec61850status_ = XbrotherStatus::CommunicationError;

    //切换报告控制块的使能状态
    auto iter = temModel->businessPool.find("reportPool");
    if (iter != temModel->businessPool.end()) {
      auto business =
          std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
      if (business != nullptr) business->setEnableStatus(false);
      business->lastTime = 0;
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

  // 加速链路故障上报：把 libiec61850 默认的 5s request / 10s connect 超时压缩
  // 业务层心跳 MmsConnection_getDomainNames 必须在 kIec61850RequestTimeoutMs 内返回；
  // 重连 IedConnection_connect 必须在 kIec61850ConnectTimeoutMs 内返回，
  // 避免任何单次底层调用阻塞整个状态机。
  IedConnection_setConnectTimeout(ConnA, kIec61850ConnectTimeoutMs);
  IedConnection_setRequestTimeout(ConnA, kIec61850RequestTimeoutMs);
  IedConnection_setConnectTimeout(ConnB, kIec61850ConnectTimeoutMs);
  IedConnection_setRequestTimeout(ConnB, kIec61850RequestTimeoutMs);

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