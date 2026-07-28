#include "internal/pkg/role/role_manager.h"

#include <cinatra.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <chrono>

#include "pkg/error/error_code.h"
#include "pkg/util/log/log.h"

namespace xbrother {

namespace {

constexpr int kHaQueryTimeoutSec = 3;
constexpr int kMonitorIntervalMs = 1000;

std::string BuildHttpUrl(const std::string& host_port, const std::string& path) {
  if (host_port.empty()) {
    return {};
  }
  if (host_port.rfind("http://", 0) == 0 || host_port.rfind("https://", 0) == 0) {
    return host_port + path;
  }
  return "http://" + host_port + path;
}

}  // namespace

RoleManager& RoleManager::Instance() {
  static RoleManager inst;
  return inst;
}

RoleManager::~RoleManager() { StopMonitor(); }

void RoleManager::Init(const HAConf& conf) {
  conf_ = conf;
  manual_override_ = false;
  // 此处只保存运行参数；ha_mode 等到 SetHaMode() 才注入。
  // 默认按"非 DR 模式 = 单点 master"，避免上层在调用 SetHaMode 之前误判 standby。
  dr_hot_standby_ = false;
  UpdateMasterState(true, false);
}

void RoleManager::SetHaMode(const std::string& mode) {
  ha_mode_ = mode;
  const bool dr = IsDisasterRecoveryHotStandbyMode(mode);
  dr_hot_standby_ = dr;

  if (!dr) {
    manual_override_ = false;
    UpdateMasterState(true, false);
    Info("HA mode '{}', run as master", ha_mode_.empty() ? "default" : ha_mode_);
    return;
  }

  bool is_master = false;
  if (!conf_.ha_addr.empty() && QueryIsMasterFromHaService(&is_master)) {
    UpdateMasterState(is_master, false);
    Info("HA DR hot-standby init: ha_addr={}, isMaster={}", conf_.ha_addr,
         is_master_.load());
  } else {
    UpdateMasterState(false, false);
    Warn("HA DR hot-standby init: query ha_addr failed, default to standby");
  }
}

void RoleManager::StartMonitor() {
  if (!dr_hot_standby_ || monitor_running_.exchange(true)) {
    return;
  }
  monitor_thread_ = std::thread([this] { MonitorLoop(); });
  Info("RoleManager monitor started, ha_addr={}, self_ha_addr={}", conf_.ha_addr,
       conf_.self_ha_addr);
}

void RoleManager::StopMonitor() {
  if (!monitor_running_.exchange(false)) {
    return;
  }
  if (monitor_thread_.joinable()) {
    monitor_thread_.join();
  }
}

bool RoleManager::IsMaster() const { return is_master_.load(); }

std::string RoleManager::GetCurrentMode() const {
  if (!dr_hot_standby_) {
    if (ha_mode_.empty()) {
      return "standby";
    }
    return ha_mode_;
  }
  return is_master_.load() ? "active" : "standby";
}

int RoleManager::SwitchMode(const std::string& mode) {
  std::string m = mode;
  std::transform(m.begin(), m.end(), m.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  std::string current_mode = GetCurrentMode();
  if (current_mode == m) {
    // Info("SwitchMode: no need switch mode, current mode is {}", current_mode);
    return SUCCESS_X;
  }
  if (m == "active") {
    manual_override_ = true;
    manual_is_master_ = true;
    UpdateMasterState(true, true);
    Info("SwitchMode: forced master");
    return SUCCESS_X;
  }

  if (m == "standby") {
    manual_override_ = true;
    manual_is_master_ = false;
    UpdateMasterState(false, true);
    Info("SwitchMode: forced standby");
    return SUCCESS_X;
  }

  Error("SwitchMode: unsupported mode '{}'", mode);
  return PARAMS_ERROR;
}

void RoleManager::SetRoleChangeCallback(RoleChangeCallback cb) {
  std::lock_guard<std::mutex> lock(cb_mutex_);
  role_change_cb_ = std::move(cb);
}

void RoleManager::MonitorLoop() {
  while (monitor_running_.load()) {
    if (!manual_override_.load()) {
      bool is_master = false;
      if (!conf_.ha_addr.empty() && QueryIsMasterFromHaService(&is_master)) {
        UpdateMasterState(is_master, true);
      }
    } else {
      UpdateMasterState(manual_is_master_.load(), false);
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(kMonitorIntervalMs));
  }
}

bool RoleManager::QueryIsMasterFromHaService(bool* is_master) {
  if (is_master == nullptr || conf_.ha_addr.empty()) {
    return false;
  }

  const std::string url = BuildHttpUrl(conf_.ha_addr, "/api/v1/ha/status");
  auto cli = cinatra::client_factory::instance().new_client();
  std::shared_ptr<void> guard{nullptr, [&](auto&&) { cli->close(); }};
  auto resp = cli->get(url, kHaQueryTimeoutSec);
  if (resp.status != 200 || resp.resp_body.empty()) {
    return false;
  }

  try {
    auto json = nlohmann::json::parse(resp.resp_body);
    if (!json.contains("mode") || !json["mode"].is_string()) {
      Debug("QueryIsMasterFromHaService: no 'mode' field in resp={}", resp.resp_body);
      return false;
    }
    std::string mode = json["mode"].get<std::string>();
    std::transform(mode.begin(), mode.end(), mode.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (mode == "active") {
      *is_master = true;
      return true;
    }
    if (mode == "standby") {
      *is_master = false;
      return true;
    }
    Debug("QueryIsMasterFromHaService: unknown mode='{}'", mode);
    return false;
  } catch (const std::exception& e) {
    Debug("QueryIsMasterFromHaService parse failed url={} err={}", url, e.what());
    return false;
  }
}

void RoleManager::UpdateMasterState(bool is_master, bool notify) {
  const bool prev = is_master_.exchange(is_master);
  if (!notify || prev == is_master) {
    return;
  }
  std::lock_guard<std::mutex> lock(cb_mutex_);
  if (role_change_cb_) {
    role_change_cb_(is_master);
  }
}

}  // namespace xbrother
