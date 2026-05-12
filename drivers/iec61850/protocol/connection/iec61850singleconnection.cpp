#include "iec61850singleconnection.h"

#include <thread>

#include "../iec61850_board.h"

namespace {
// ======= 链路故障快速上报的调参（单网版，与双网版保持一致） =======
// 旧实现：
//   (1) 没有应用层心跳，完全靠 IedConnection_getState 被动感知（依赖 TCP keepalive ~9s 才置死）；
//   (2) 一旦感知断了，要先做 2 次 10s 的临时连接探测才调 virDevInterrupt()，合计最坏 40s+。
// 新实现：
//   (A) 心跳 = MmsConnection_getDomainNames，走 Connect() 设定的 1.5s request timeout；
//   (B) 连续 kIec61850MaxHeartbeatFail 次心跳失败 → 立即 virDevInterrupt()；
//   (C) 重连单次 connect 超时压到 2s，避免阻塞状态机。
// 单网版只探测 ConnA，worst case ≈ req × N + sleep × (N-1)
//   = 1 + 0.5 + 1 ≈ 2.5s
// 比双网版更敏感，可以适当把 Fail 阈值加大到 3，避免偶发 jitter 误报。
constexpr uint32_t kIec61850RequestTimeoutMs = 1000;
constexpr uint32_t kIec61850ConnectTimeoutMs = 2000;
constexpr int kIec61850HeartbeatIntervalMs = 500;
constexpr int kIec61850MaxHeartbeatFail = 3;
}  // namespace

IEC61850Singleconnection::IEC61850Singleconnection(
    std::shared_ptr<NetParam> net) {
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

// 负责心跳、故障上报和重连。
// 新版语义：
//   1. 心跳循环：每 kIec61850HeartbeatIntervalMs 一次，走 MmsConnection_getDomainNames；
//      连续 kIec61850MaxHeartbeatFail 次失败，或底层 state 已非 CONNECTED，立即跳出；
//   2. 上报 virDevInterrupt()，禁用 reportpool；
//   3. 重连循环：每 300ms 尝试一次 IedConnection_connect（connect timeout 2s）；
//   4. 恢复后 virDevNormal() 并重启业务池。
void IEC61850Singleconnection::ConnectionRecoverer() {
  IedClientError err;
  auto temModel = model_.lock();
  if (temModel == nullptr) return;
  auto temBoard = temModel->board.lock();
  if (temBoard == nullptr) return;

  while (1) {
    int heartbeatFailCnt = 0;

    // ========== 心跳循环 ==========
    while (IedConnection_getState(this->ConnA) == IED_STATE_CONNECTED &&
           heartbeatFailCnt < kIec61850MaxHeartbeatFail) {
      // 拉起 reportpool（部分报告使能失败由业务线程自己拉起，这里保持原行为）
      auto iter = temModel->businessPool.find("reportPool");
      if (iter != temModel->businessPool.end()) {
        auto reportpool =
            std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
        if (reportpool != nullptr && !reportpool->isRun()) {
          reportpool->restart();
          Info("board {} reportpool restart",
               temBoard->board_info_->resource_id);
        }
      }

      // 主动心跳：走 1.5s request timeout，拔网线/对端掉电时能快速拿到错误
      MmsError mmsError = MMS_ERROR_NONE;
      MmsConnection_getDomainNames(
          IedConnection_getMmsConnection(this->ConnA), &mmsError);
      if (mmsError != MMS_ERROR_NONE ||
          IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED) {
        ++heartbeatFailCnt;
        Debug("iec61850 single heartbeat fail {}/{} mms:{} state:{}",
              heartbeatFailCnt, kIec61850MaxHeartbeatFail, (int)mmsError,
              (int)IedConnection_getState(this->ConnA));
      } else {
        if (heartbeatFailCnt > 0) {
          Debug("iec61850 single heartbeat recovered (was {} fails)",
                heartbeatFailCnt);
        }
        heartbeatFailCnt = 0;
      }

      // 退出/关闭检查（放在 sleep 前）
      if (this->getTerminalFlag() == false) {
        Info("board {} connection exit", temBoard->board_info_->resource_id);
        return;
      }
      if (this->is_close == 1) {
        Info("board {} connection is_close",
             temBoard->board_info_->resource_id);
        return;
      }

      std::this_thread::sleep_for(
          std::chrono::milliseconds(kIec61850HeartbeatIntervalMs));
    }

    // ========== 走到这里：链路已失效 ==========
    Info(
        "iec61850 single board {} connection down (heartbeatFail={}), mark "
        "virDevInterrupt",
        temBoard->board_info_->resource_id, heartbeatFailCnt);
    temBoard->status_.virDevInterrupt();
    {
      auto iter = temModel->businessPool.find("reportPool");
      if (iter != temModel->businessPool.end()) {
        auto business =
            std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
        if (business != nullptr) {
          business->setEnableStatus(false);
          business->lastTime = 0;
        }
      }
    }

    // ========== 重连循环 ==========
    int tryNum = 0;
    while (IedConnection_getState(this->ConnA) != IED_STATE_CONNECTED) {
      std::this_thread::sleep_for(std::chrono::milliseconds(300));
      if (this->is_close == 1) {
        Info("board {} connection is_close",
             temBoard->board_info_->resource_id);
        return;
      }
      if (this->getTerminalFlag() == false) {
        std::cout << "ConnectionRecoverer exit" << std::endl;
        return;
      }
      if (tryNum % 20 == 0) {
        Info("board {} connection try reconnect",
             temBoard->board_info_->resource_id);
      }
      tryNum++;
      // connect timeout 已设为 2s，不会再长时间阻塞
      IedConnection_connect(this->ConnA, &err, netParam->IPA.c_str(),
                            netParam->port);
    }

    Info("board {} connection reconnect success",
         temBoard->board_info_->resource_id);
    temBoard->status_.virDevNormal();
    for (auto& par : temModel->businessPool) {
      par.second->restart();
    }
  }
}

IedClientError IEC61850Singleconnection::Connect() {
  IedClientError err;

  // 加速链路故障上报：压缩 libiec61850 默认 request/connect 超时（见文件顶注释）
  IedConnection_setConnectTimeout(ConnA, kIec61850ConnectTimeoutMs);
  IedConnection_setRequestTimeout(ConnA, kIec61850RequestTimeoutMs);

  std::cout << "ip1:" << netParam->IPA.c_str() << " " << netParam->port
            << std::endl;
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
