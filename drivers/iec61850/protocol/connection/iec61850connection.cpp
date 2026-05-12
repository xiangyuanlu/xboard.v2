//
// Created by QT-20210609 on 2022/4/18.
//

#include "iec61850connection.h"

#include <algorithm>
#include <thread>

#include "../iec61850_board.h"
#include "iec61850model.h"

namespace {
// 双网修复目标：
// 1. 心跳探测与业务连接彻底解耦，避免把 1s request timeout 施加到真实采集链路；
// 2. available() 只反映当前 RunningConn 是否可用，而不是“A/B 任一链路是否可用”；
// 3. 当前链路坏、备链好时，优先切 RunningConn，而不是先报整体中断；
// 4. interrupt -> normal 增加迟滞，避免弱网下反复抖动；
// 5. 不在持有 mu 的情况下做阻塞 connect，减少卡顿放大。
constexpr uint32_t kIec61850ProbeRequestTimeoutMs = 1000;     // 仅 probe 使用
constexpr uint32_t kIec61850ProbeConnectTimeoutMs = 1000;     // 仅 probe 使用
constexpr uint32_t kIec61850BusinessConnectTimeoutMs = 2000;  // 业务连接恢复
constexpr int kIec61850HeartbeatIntervalMs = 500;
constexpr int kIec61850MaxHeartbeatFail = 2;
constexpr int kIec61850RecoverySuccessNeed = 2;

struct DualHeartbeatState {
  IedConnection probeA = nullptr;
  IedConnection probeB = nullptr;
  std::string probeARef;
  std::string probeBRef;
};

std::mutex g_dualHeartbeatStateMu;
std::map<const IEC61850connection*, DualHeartbeatState> g_dualHeartbeatStates;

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

DualHeartbeatState& GetDualHeartbeatState(const IEC61850connection* self) {
  std::lock_guard<std::mutex> guard(g_dualHeartbeatStateMu);
  auto& state = g_dualHeartbeatStates[self];
  if (state.probeA == nullptr) {
    state.probeA = IedConnection_create();
    ConfigureProbeConnection(state.probeA);
  }
  if (state.probeB == nullptr) {
    state.probeB = IedConnection_create();
    ConfigureProbeConnection(state.probeB);
  }
  return state;
}

void DestroyDualHeartbeatState(const IEC61850connection* self) {
  std::lock_guard<std::mutex> guard(g_dualHeartbeatStateMu);
  auto iter = g_dualHeartbeatStates.find(self);
  if (iter == g_dualHeartbeatStates.end()) return;
  DestroyConnection(iter->second.probeA);
  DestroyConnection(iter->second.probeB);
  g_dualHeartbeatStates.erase(iter);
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
      if (IedConnection_getState(probe) != IED_STATE_CONNECTED)
      IedConnection_close(probe);
      return false;
    }
  }

  IedClientError err = IED_ERROR_OK;
  if (!ReadProbeObject(probe, probeRef, &err) ||
      IedConnection_getState(probe) != IED_STATE_CONNECTED) {
    if (readErr != nullptr) *readErr = err;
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

bool SwitchRunningConnection(IEC61850connection* self, NetworkIndex network) {
  std::lock_guard<std::mutex> guard(self->mu);
  if (network == NetworkIndex::A) {
    if (self->RunningConn == self->ConnA &&
        self->RunningNetwork == NetworkIndex::A) {
      return false;
    }
    self->RunningConn = self->ConnA;
    self->RunningIP = self->netParam->IPA;
    self->RunningNetwork = NetworkIndex::A;
    return true;
  }
  if (network == NetworkIndex::B) {
    if (self->RunningConn == self->ConnB &&
        self->RunningNetwork == NetworkIndex::B) {
      return false;
    }
    self->RunningConn = self->ConnB;
    self->RunningIP = self->netParam->IPB;
    self->RunningNetwork = NetworkIndex::B;
    return true;
  }
  return false;
}

void SetNetState(IEC61850connection* self, bool healthy) {
  std::unique_lock<std::mutex> lock(self->statMu);
  self->netstate = healthy;
}

bool RestartReportPoolIfNeeded(const std::shared_ptr<IEC61850Model>& model) {
  auto iter = model->businessPool.find("reportPool");
  if (iter == model->businessPool.end()) return false;
  auto reportpool = std::dynamic_pointer_cast<IEC61850reportpool>(iter->second);
  if (reportpool != nullptr && !reportpool->isRun()) {
    reportpool->restart();
    Info("report restart");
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

NetworkIndex PickRecoveryNetwork(NetworkIndex current, bool aReady, bool bReady) {
  if (current == NetworkIndex::A && aReady) return NetworkIndex::A;
  if (current == NetworkIndex::B && bReady) return NetworkIndex::B;
  if (aReady) return NetworkIndex::A;
  if (bReady) return NetworkIndex::B;
  return NetworkIndex::unKnown;
}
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
  {
    std::lock_guard<std::mutex> guard(mu);
    RunningConn = nullptr;
  }
  // 等待结束
  if (TcpAliveKeeper.joinable()) TcpAliveKeeper.join();
  DestroyDualHeartbeatState(this);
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
  {
    std::lock_guard<std::mutex> guard(mu);
    RunningConn = nullptr;
  }
  // 等待结束
  if (TcpAliveKeeper.joinable()) TcpAliveKeeper.join();
  DestroyDualHeartbeatState(this);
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
  auto& heartbeatState = GetDualHeartbeatState(this);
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
  Info("iec61850 dual listener retries={} interval={}ms connectTimeout={}ms",
       maxHeartbeatFail, heartbeatIntervalMs, netParam->connectTimeout);
  bool interrupted = false;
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

    if (!interrupted) {
      int heartbeatFailCnt = 0;
      // 用 while(true) + 后置 ++ >= 判定，与单网 ConnectionRecoverer 语义对齐：
      // retries==0 时至少跑一次 probe 再根据真实结果决定 interrupt，
      // 不会出现"不做探测直接断言中断"的异常（与单网对齐，避免 N/I 状态抖动）。
      while (true) {
        IedClientError probeConnectErrA = IED_ERROR_OK;
        IedClientError probeConnectErrB = IED_ERROR_OK;
        IedClientError probeReadErrA = IED_ERROR_OK;
        IedClientError probeReadErrB = IED_ERROR_OK;
        const bool probeAOk =
            ProbeHeartbeat(heartbeatState.probeA, &heartbeatState.probeARef,
                           netParam->IPA, netParam->port, &probeConnectErrA,
                           &probeReadErrA);
        const bool probeBOk =
            ProbeHeartbeat(heartbeatState.probeB, &heartbeatState.probeBRef,
                           netParam->IPB, netParam->port, &probeConnectErrB,
                           &probeReadErrB);

        NetworkIndex runningNetwork = this->GetNetworkIndex();
        bool runningReady = false;
        bool switched = false;

        if (runningNetwork == NetworkIndex::A) {
          if (probeAOk) {
            runningReady =
                EnsureBusinessConnected(this->ConnA, netParam->IPA,
                                        netParam->port, nullptr);
          }
          if (!runningReady && probeBOk &&
              EnsureBusinessConnected(this->ConnB, netParam->IPB,
                                      netParam->port, nullptr)) {
            switched = SwitchRunningConnection(this, NetworkIndex::B);
            runningReady = true;
            runningNetwork = NetworkIndex::B;
          }
        } else if (runningNetwork == NetworkIndex::B) {
          if (probeBOk) {
            runningReady =
                EnsureBusinessConnected(this->ConnB, netParam->IPB,
                                        netParam->port, nullptr);
          }
          if (!runningReady && probeAOk &&
              EnsureBusinessConnected(this->ConnA, netParam->IPA,
                                      netParam->port, nullptr)) {
            switched = SwitchRunningConnection(this, NetworkIndex::A);
            runningReady = true;
            runningNetwork = NetworkIndex::A;
          }
        } else {
          if (probeAOk &&
              EnsureBusinessConnected(this->ConnA, netParam->IPA,
                                      netParam->port, nullptr)) {
            switched = SwitchRunningConnection(this, NetworkIndex::A);
            runningReady = true;
            runningNetwork = NetworkIndex::A;
          } else if (probeBOk &&
                     EnsureBusinessConnected(this->ConnB, netParam->IPB,
                                             netParam->port, nullptr)) {
            switched = SwitchRunningConnection(this, NetworkIndex::B);
            runningReady = true;
            runningNetwork = NetworkIndex::B;
          }
        }

        SetNetState(this, runningReady);

        if (switched) {
          if (runningNetwork == NetworkIndex::A) {
            std::cout << "change to ethernet A" << std::endl;
            Info("net change to ethernet A");
          } else if (runningNetwork == NetworkIndex::B) {
            std::cout << "change to ethernet B" << std::endl;
            Info("net change to ethernet B");
          }
          // 双网热切换后，需要强制让绑定旧连接的业务对象（report/control 等）
          // 完整释放并重新绑定到新的 RunningConn。仅调 restart() 对 reportPool 不够，
          // 因为 reportPool 在 run=true 时 start() 会直接返回。
          for (auto& par : temModel->businessPool) {
            par.second->exit();
            par.second->restart();
          }
        }

        if (!runningReady) {
          ++heartbeatFailCnt;
          Debug(
              "iec61850 dual heartbeat fail {}/{} probeAConnect:{} probeARead:{} "
              "probeBConnect:{} probeBRead:{} running:{}",
              heartbeatFailCnt, maxHeartbeatFail,
              (int)probeConnectErrA, (int)probeReadErrA, (int)probeConnectErrB,
              (int)probeReadErrB, (int)this->GetNetworkIndex());
          if (heartbeatFailCnt >= maxHeartbeatFail) {
            break;
          }
        } else {
          if (heartbeatFailCnt > 0) {
            Debug("iec61850 dual heartbeat recovered (was {} fails)",
                  heartbeatFailCnt);
          }
          heartbeatFailCnt = 0;
          RestartReportPoolIfNeeded(temModel);
        }

        lastTime = getMillisecondTimeNow();
        if (this->getTerminalFlag() == false) {
          Info("board connection exit");
          return;
        }
        if (this->is_close == 1) return;

        std::this_thread::sleep_for(
            std::chrono::milliseconds(heartbeatIntervalMs));
      }

      SetNetState(this, false);
      if (this->is_close == 1) return;

      interrupted = true;
      Info("iec61850 dual board connection down, mark virDevInterrupt");
      temBoard->status_.virDevInterrupt();
      DisableReportPool(temModel);
    }

    int recoverySuccessCnt = 0;
    while (recoverySuccessCnt < kIec61850RecoverySuccessNeed) {
      IedClientError probeConnectErrA = IED_ERROR_OK;
      IedClientError probeConnectErrB = IED_ERROR_OK;
      IedClientError probeReadErrA = IED_ERROR_OK;
      IedClientError probeReadErrB = IED_ERROR_OK;
      const bool probeAOk =
          ProbeHeartbeat(heartbeatState.probeA, &heartbeatState.probeARef,
                         netParam->IPA, netParam->port, &probeConnectErrA,
                         &probeReadErrA);
      const bool probeBOk =
          ProbeHeartbeat(heartbeatState.probeB, &heartbeatState.probeBRef,
                         netParam->IPB, netParam->port, &probeConnectErrB,
                         &probeReadErrB);

      NetworkIndex target = PickRecoveryNetwork(this->GetNetworkIndex(),
                                                probeAOk, probeBOk);
      bool recovered = false;

      if (target == NetworkIndex::A) {
        recovered = EnsureBusinessConnected(this->ConnA, netParam->IPA,
                                            netParam->port, nullptr);
      } else if (target == NetworkIndex::B) {
        recovered = EnsureBusinessConnected(this->ConnB, netParam->IPB,
                                            netParam->port, nullptr);
      }

      if (recovered) {
        bool switched = SwitchRunningConnection(this, target);
        ++recoverySuccessCnt;
        if (switched) {
          if (target == NetworkIndex::A) {
            std::cout << "change to ethernet A" << std::endl;
            Info("net change to ethernet A");
          } else {
            std::cout << "change to ethernet B" << std::endl;
            Info("net change to ethernet B");
          }
        }
        if (recoverySuccessCnt >= kIec61850RecoverySuccessNeed) {
          break;
        }
        SetNetState(this, false);
      } else {
        SetNetState(this, false);
        recoverySuccessCnt = 0;
        Debug(
            "iec61850 dual recovery waiting probeAConnect:{} probeARead:{} "
            "probeBConnect:{} probeBRead:{} target:{}",
            (int)probeConnectErrA, (int)probeReadErrA, (int)probeConnectErrB,
            (int)probeReadErrB, (int)target);
      }

      if (this->getTerminalFlag() == false) {
        Info("board connection exit");
        return;
      }
      if (this->is_close == 1) return;
      if (recoverySuccessCnt < kIec61850RecoverySuccessNeed) {
        std::this_thread::sleep_for(
            std::chrono::milliseconds(heartbeatIntervalMs));
      }
    }

    if (this->getTerminalFlag() == false) {
      Info("board connection exit");
      return;
    }
    if (this->is_close == 1) return;

    SetNetState(this, true);
    interrupted = false;
    Info("iec61850 dual board connection recovered, mark virDevNormal");
    temBoard->status_.virDevNormal();
    for (auto& par : temModel->businessPool) {
      par.second->exit();
      par.second->restart();
    }
  }
}

IedClientError IEC61850connection::Connect() {
  IedClientError err1;
  IedClientError err2;

  // 业务连接只压缩 connect timeout，不动 request timeout。
  // 应用层心跳改走独立 probe connection，避免正常采集/控制/GI 也被 1s request timeout 误伤。
  // connectTimeout 支持被 UI 配置覆盖；≤0 时回落到默认 2s。
  const uint32_t businessConnectTimeoutMs =
      (netParam->connectTimeout > 0)
          ? static_cast<uint32_t>(netParam->connectTimeout)
          : kIec61850BusinessConnectTimeoutMs;
  IedConnection_setConnectTimeout(ConnA, businessConnectTimeoutMs);
  IedConnection_setConnectTimeout(ConnB, businessConnectTimeoutMs);

  Info("IPA {} port {} connecting (businessConnectTimeout={}ms)", netParam->IPA,
       netParam->port, businessConnectTimeoutMs);
  IedConnection_connect(ConnA, &err1, netParam->IPA.c_str(), netParam->port);

  Info("IPB {} port {} connecting (businessConnectTimeout={}ms)", netParam->IPB,
       netParam->port, businessConnectTimeoutMs);
  IedConnection_connect(ConnB, &err2, netParam->IPB.c_str(), netParam->port);

  if (err1 == IED_ERROR_OK) {
    std::lock_guard<std::mutex> guard(mu);
    RunningIP = netParam->IPA;
    RunningNetwork = NetworkIndex::A;
    RunningConn = ConnA;
  } else if (err2 == IED_ERROR_OK) {
    std::lock_guard<std::mutex> guard(mu);
    RunningIP = netParam->IPB;
    RunningNetwork = NetworkIndex::B;
    RunningConn = ConnB;
  } else {
    // 双网首连全失败时，也要把监听线程拉起来，后续才能后台自愈。
    std::lock_guard<std::mutex> guard(mu);
    RunningIP = netParam->IPA;
    RunningNetwork = NetworkIndex::A;
    RunningConn = ConnA;
  }
  is_close = 0;

  if (!TcpAliveKeeper.joinable()) {
    TcpAliveKeeper = std::thread(&IEC61850connection::ConnectionListen, this);
  }

  auto connModel = model_.lock();
  auto temBoard = connModel ? connModel->board.lock() : nullptr;
  if (err1 != IED_ERROR_OK && err2 != IED_ERROR_OK) {
    if (temBoard != nullptr)
      Error("board {} connect failed!", temBoard->board_info_->resource_id);
    else
      Error("board connect failed!");
    SetNetState(this, false);
    return err1;
  }

  SetNetState(this, true);
  return IED_ERROR_OK;
}

bool IEC61850connection::available() {
  auto runningConn = this->GetRunningConn();
  if (runningConn == nullptr) return false;
  if (IedConnection_getState(runningConn) != IED_STATE_CONNECTED) return false;
  if (!netOk())
    return false;
  return true;
}

void IEC61850connection::Close() {
  is_close = 1;
  if (TcpAliveKeeper.joinable()) TcpAliveKeeper.join();
  DestroyDualHeartbeatState(this);

  {
    std::lock_guard<std::mutex> guard(mu);
    RunningConn = nullptr;
  }
  IedConnection_close(ConnA);
  IedConnection_close(ConnB);
  Info("board stop collect ,close connect");
}

IedConnection IEC61850connection::GetConnection() {
  std::lock_guard<std::mutex> lg(mu);
  return RunningConn;
}

IedConnection IEC61850connection::GetRunningConn() {
  std::lock_guard<std::mutex> lg(mu);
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