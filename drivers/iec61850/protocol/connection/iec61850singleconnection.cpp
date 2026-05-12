#include "iec61850singleconnection.h"

#include <algorithm>
#include <thread>

#include "../iec61850_board.h"

namespace {
// 单网修复目标：
// 1. 心跳连接与业务连接解耦，避免把 1s request timeout 施加到真实采集链路；
// 2. 引入 fail/recover 迟滞，避免弱网下 virDevInterrupt()/virDevNormal() 抖动；
// 3. available() 同时看业务连接 state 和应用层心跳 netstate；
// 4. 恢复前要求连续多次成功心跳，而不是“一次 connect 成功就恢复正常”。
constexpr uint32_t kIec61850ProbeRequestTimeoutMs = 1000;
constexpr uint32_t kIec61850ProbeConnectTimeoutMs = 1000;
constexpr uint32_t kIec61850BusinessConnectTimeoutMs = 2000;
constexpr int kIec61850HeartbeatIntervalMs = 500;
constexpr int kIec61850MaxHeartbeatFail = 3;
constexpr int kIec61850RecoverySuccessNeed = 2;

struct SingleHeartbeatState {
  IedConnection probe = nullptr;
  std::string probeRef;
};

std::mutex g_singleHeartbeatStateMu;
std::map<const IEC61850Singleconnection*, SingleHeartbeatState>
    g_singleHeartbeatStates;

void ConfigureProbeConnection(IedConnection conn) {
  if (conn == nullptr) return;
  IedConnection_setConnectTimeout(conn, kIec61850ProbeConnectTimeoutMs);
  IedConnection_setRequestTimeout(conn, kIec61850ProbeRequestTimeoutMs);
}

void DestroyConnection(IedConnection& conn) {
  if (conn == nullptr) return;
  IedConnection_close(conn);
  IedConnection_destroy(conn);
  conn = nullptr;
}

SingleHeartbeatState& GetSingleHeartbeatState(
    const IEC61850Singleconnection* self) {
  std::lock_guard<std::mutex> guard(g_singleHeartbeatStateMu);
  auto& state = g_singleHeartbeatStates[self];
  if (state.probe == nullptr) {
    state.probe = IedConnection_create();
    ConfigureProbeConnection(state.probe);
  }
  return state;
}

void DestroySingleHeartbeatState(const IEC61850Singleconnection* self) {
  std::lock_guard<std::mutex> guard(g_singleHeartbeatStateMu);
  auto iter = g_singleHeartbeatStates.find(self);
  if (iter == g_singleHeartbeatStates.end()) return;
  DestroyConnection(iter->second.probe);
  g_singleHeartbeatStates.erase(iter);
}

bool ReadProbeObject(IedConnection probe, std::string* probeRef,
                     IedClientError* readErr) {
  if (readErr != nullptr) *readErr = IED_ERROR_OK;

  IedClientError err = IED_ERROR_OK;
  if (probeRef == nullptr) {
    if (readErr != nullptr) *readErr = IED_ERROR_USER_PROVIDED_INVALID_ARGUMENT;
    return false;
  }

  if (probeRef->empty()) {
    LinkedList logicalDevices = IedConnection_getLogicalDeviceList(probe, &err);
    if (err != IED_ERROR_OK || logicalDevices == nullptr) {
      if (readErr != nullptr) *readErr = err;
      return false;
    }

    LinkedList firstDevice = LinkedList_getNext(logicalDevices);
    if (firstDevice == nullptr || firstDevice->data == nullptr) {
      LinkedList_destroy(logicalDevices);
      if (readErr != nullptr) *readErr = IED_ERROR_OBJECT_REFERENCE_INVALID;
      return false;
    }

    *probeRef =
        std::string(static_cast<char*>(firstDevice->data)) + "/LLN0.Mod.stVal";
    LinkedList_destroy(logicalDevices);
  }

  MmsValue* value =
      IedConnection_readObject(probe, &err, probeRef->c_str(), IEC61850_FC_ST);
  const bool ok = (err == IED_ERROR_OK && value != nullptr &&
                   MmsValue_getType(value) != MMS_DATA_ACCESS_ERROR);
  if (value != nullptr) MmsValue_delete(value);

  if (readErr != nullptr) *readErr = err;
  return ok;
}

bool ProbeHeartbeat(IedConnection probe, std::string* probeRef,
                    const std::string& ip, int port, IedClientError* connectErr,
                    IedClientError* readErr) {
  if (connectErr != nullptr) *connectErr = IED_ERROR_OK;
  if (readErr != nullptr) *readErr = IED_ERROR_OK;
  if (probe == nullptr) return false;

  ConfigureProbeConnection(probe);
  if (IedConnection_getState(probe) != IED_STATE_CONNECTED) {
    IedClientError err;
    IedConnection_connect(probe, &err, ip.c_str(), port);
    if (connectErr != nullptr) *connectErr = err;
    if (err != IED_ERROR_OK ||
        IedConnection_getState(probe) != IED_STATE_CONNECTED) {
      IedConnection_close(probe);
      return false;
    }
  }

  IedClientError err = IED_ERROR_OK;
  if (!ReadProbeObject(probe, probeRef, &err) ||
      IedConnection_getState(probe) != IED_STATE_CONNECTED) {
    if (readErr != nullptr) *readErr = err;
    if (IedConnection_getState(probe) != IED_STATE_CONNECTED)
    IedConnection_close(probe);
    return false;
  }

  return true;
}

bool EnsureBusinessConnected(IedConnection conn, const std::string& ip, int port,
                             IedClientError* connectErr) {
  if (connectErr != nullptr) *connectErr = IED_ERROR_OK;
  if (conn == nullptr) return false;
  if (IedConnection_getState(conn) == IED_STATE_CONNECTED) return true;

  IedClientError err;
  IedConnection_connect(conn, &err, ip.c_str(), port);
  if (connectErr != nullptr) *connectErr = err;
  return (err == IED_ERROR_OK &&
          IedConnection_getState(conn) == IED_STATE_CONNECTED);
}

void SetNetState(IEC61850Singleconnection* self, bool healthy) {
  std::unique_lock<std::mutex> lock(self->statMu);
  self->netstate = healthy;
}

bool RestartReportPoolIfNeeded(const std::shared_ptr<IEC61850Model>& model,
                               const std::shared_ptr<Board>& board) {
  auto iter = model->businessPool.find("reportPool");
  if (iter == model->businessPool.end()) return false;
  auto reportpool = std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
  if (reportpool != nullptr && !reportpool->isRun()) {
    reportpool->restart();
    Info("board {} reportpool restart", board->board_info_->resource_id);
    return true;
  }
  return false;
}

void DisableReportPool(const std::shared_ptr<IEC61850Model>& model) {
  auto iter = model->businessPool.find("reportPool");
  if (iter == model->businessPool.end()) return;
  auto business = std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
  if (business != nullptr) {
    business->setEnableStatus(false);
    business->lastTime = 0;
  }
}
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
  {
    std::lock_guard<std::mutex> guard(mu);
    RunningConn = nullptr;
  }
  if (TcpRecoverer.joinable()) TcpRecoverer.join();
  DestroySingleHeartbeatState(this);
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
  {
    std::lock_guard<std::mutex> guard(mu);
    RunningConn = nullptr;
  }
  if (TcpRecoverer.joinable()) TcpRecoverer.join();
  DestroySingleHeartbeatState(this);
  if (ConnA != nullptr) {
    IedConnection_close(ConnA);
    IedConnection_destroy(ConnA);
    ConnA = nullptr;
  }
  Info("iec61850 connection exit");
  return true;
}

void IEC61850Singleconnection::ConnectionRecoverer() {
  auto& heartbeatState = GetSingleHeartbeatState(this);
  auto temModel = model_.lock();
  if (temModel == nullptr) return;
  auto temBoard = temModel->board.lock();
  if (temBoard == nullptr) return;

  // 吸收 UI 配置（config_ui.xml / schema 里的 reconnectRetries / reconnectInterval），
  // 连接层不再使用固定常量，以免和产品承诺的"用户可调"语义冲突。
  // agent 层已经过滤掉非法值，这里只做最后一道兜底。
  const int maxHeartbeatFail = (netParam->reconnectRetries >= 0)
                                   ? netParam->reconnectRetries
                                   : kIec61850MaxHeartbeatFail;
  const int heartbeatIntervalMs =
      std::max(100, (netParam->reconnectInterval > 0)
                        ? netParam->reconnectInterval
                        : kIec61850HeartbeatIntervalMs);
  Info(
      "iec61850 single recoverer retries={} interval={}ms connectTimeout={}ms",
      maxHeartbeatFail, heartbeatIntervalMs, netParam->connectTimeout);

  bool interrupted = false;
  int heartbeatFailCnt = 0;
  int recoverySuccessCnt = 0;

  while (1) {
    IedClientError probeConnectErr = IED_ERROR_OK;
    IedClientError businessConnectErr = IED_ERROR_OK;
    IedClientError probeReadErr = IED_ERROR_OK;
    const bool probeOk =
        ProbeHeartbeat(heartbeatState.probe, &heartbeatState.probeRef,
                       netParam->IPA, netParam->port, &probeConnectErr,
                       &probeReadErr);
    bool runningReady = false;
    if (probeOk) {
      runningReady =
          EnsureBusinessConnected(this->ConnA, netParam->IPA, netParam->port,
                                  &businessConnectErr);
    }

    if (!interrupted) {
      SetNetState(this, runningReady);
      if (!runningReady) {
        ++heartbeatFailCnt;
        Debug("iec61850 single heartbeat fail {}/{} read:{} state:{}",
              heartbeatFailCnt, maxHeartbeatFail, (int)probeReadErr,
              (int)IedConnection_getState(this->ConnA));
        if (heartbeatFailCnt >= maxHeartbeatFail) {
          interrupted = true;
          recoverySuccessCnt = 0;
          SetNetState(this, false);
          Info(
              "iec61850 single board {} connection down (heartbeatFail={}), "
              "mark virDevInterrupt",
              temBoard->board_info_->resource_id, heartbeatFailCnt);
          temBoard->status_.virDevInterrupt();
          DisableReportPool(temModel);
        }
      } else {
        if (heartbeatFailCnt > 0) {
          Debug("iec61850 single heartbeat recovered (was {} fails)",
                heartbeatFailCnt);
        }
        heartbeatFailCnt = 0;
        RestartReportPoolIfNeeded(temModel, temBoard);
      }
    } else {
      if (runningReady) {
        ++recoverySuccessCnt;
        Debug("iec61850 single recovery success {}/{}",
              recoverySuccessCnt, kIec61850RecoverySuccessNeed);
        if (recoverySuccessCnt >= kIec61850RecoverySuccessNeed) {
          SetNetState(this, true);
          interrupted = false;
          heartbeatFailCnt = 0;
          Info("board {} connection reconnect success",
               temBoard->board_info_->resource_id);
          temBoard->status_.virDevNormal();
          for (auto& par : temModel->businessPool) {
            par.second->restart();
          }
        } else {
          SetNetState(this, false);
        }
      } else {
        SetNetState(this, false);
        recoverySuccessCnt = 0;
        Debug(
            "iec61850 single recovery waiting probeConnect:{} probeRead:{} "
            "businessConnect:{} state:{}",
            (int)probeConnectErr, (int)probeReadErr, (int)businessConnectErr,
            (int)IedConnection_getState(this->ConnA));
      }
    }

    if (this->getTerminalFlag() == false) {
      Info("board {} connection exit", temBoard->board_info_->resource_id);
      return;
    }
    if (this->is_close == 1) {
      Info("board {} connection is_close", temBoard->board_info_->resource_id);
      return;
    }

    std::this_thread::sleep_for(
        std::chrono::milliseconds(heartbeatIntervalMs));
  }
}

IedClientError IEC61850Singleconnection::Connect() {
  IedClientError err;

  // 保留 heartbeat 版本的语义：request timeout 只给 probe，业务连接仅调 connect timeout。
  // 如果 transfer_param 里配置了 connectTimeout，则用配置值覆盖默认的 2s。
  const uint32_t businessConnectTimeoutMs =
      (netParam->connectTimeout > 0)
          ? static_cast<uint32_t>(netParam->connectTimeout)
          : kIec61850BusinessConnectTimeoutMs;
  IedConnection_setConnectTimeout(ConnA, businessConnectTimeoutMs);

  std::cout << "ip1:" << netParam->IPA.c_str() << " " << netParam->port
            << std::endl;
  Info("ip1: {} ,port:{} connect (businessConnectTimeout={}ms)", netParam->IPA,
       netParam->port, businessConnectTimeoutMs);
  {
    std::lock_guard<std::mutex> lg(mu);
    IedConnection_connect(ConnA, &err, netParam->IPA.c_str(), netParam->port);
  }

  is_close = 0;
  {
    std::lock_guard<std::mutex> guard(mu);
    RunningConn = ConnA;
    RunningIP = netParam->IPA;
  }
  if (!this->TcpRecoverer.joinable()) {
    this->TcpRecoverer =
        std::thread(&IEC61850Singleconnection::ConnectionRecoverer, this);
  }

  auto connModel = model_.lock();
  auto temBoard = connModel ? connModel->board.lock() : nullptr;
  if (err != IED_ERROR_OK) {
    if (temBoard != nullptr)
      Error("board {} connect failed!", temBoard->board_info_->resource_id);
    else
      Error("board connect failed!");
    SetNetState(this, false);
    return err;
  }

  SetNetState(this, true);
  return IED_ERROR_OK;
}

bool IEC61850Singleconnection::netOk() {
  std::unique_lock<std::mutex> lock(this->statMu);
  return netstate;
}

bool IEC61850Singleconnection::available() {
  auto runningConn = this->GetRunningConn();
  if (runningConn == nullptr) return false;
  if (IedConnection_getState(runningConn) != IED_STATE_CONNECTED) return false;
  if (!netOk()) return false;
  return true;
}

void IEC61850Singleconnection::Close() {
  is_close = 1;
  if (TcpRecoverer.joinable()) TcpRecoverer.join();
  DestroySingleHeartbeatState(this);
  {
    std::lock_guard<std::mutex> guard(mu);
    RunningConn = nullptr;
  }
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
