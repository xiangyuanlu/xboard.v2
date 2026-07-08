#pragma once

#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

#include "internal/pkg/config/haconf.h"

namespace xbrother {

// 主备角色管理：容灾热备模式下通过 ha_addr 查询当前主机并判定本节点角色
class RoleManager {
 public:
  using RoleChangeCallback = std::function<void(bool is_master)>;

  static RoleManager& Instance();

  // 第一阶段：设置运行参数（地址、端口、密钥等），来自 xboard.json 的 ha 段。
  // 此时尚未启动监控线程；DR 模式判定要等 SetHaMode() 注入部署 ha_mode 之后。
  void Init(const HAConf& conf);

  // 第二阶段：注入部署 ha_mode（来自 collect_ke.json 的 ha.ha_mode），
  // 据此决定是否进入"容灾热备"模式。非 DR 模式下本节点直接置为 master。
  // 可重复调用（用于配置热刷新场景）。
  void SetHaMode(const std::string& mode);

  void StartMonitor();
  void StopMonitor();

  bool IsMaster() const;
  bool IsDrHotStandby() const { return dr_hot_standby_.load(); }
  std::string GetCurrentMode() const;
  int SwitchMode(const std::string& mode);

  void SetRoleChangeCallback(RoleChangeCallback cb);

 private:
  RoleManager() = default;
  ~RoleManager();
  RoleManager(const RoleManager&) = delete;
  RoleManager& operator=(const RoleManager&) = delete;

  void MonitorLoop();
  // 向 ha_addr 发 HTTP GET /api/v1/ha/status，按响应中的 mode 字段判定本节点
  // 角色：mode=="active" 即本节点为主，mode=="standby" 即为备。
  // 成功返回 true 并写入 *is_master；网络/解析失败返回 false（不修改 *is_master）。
  bool QueryIsMasterFromHaService(bool* is_master);
  void UpdateMasterState(bool is_master, bool notify);

  HAConf conf_;
  std::string ha_mode_;  // 当前部署 ha_mode（来自 collect_ke.json）
  RoleChangeCallback role_change_cb_;
  std::mutex cb_mutex_;

  std::atomic<bool> is_master_{true};
  std::atomic<bool> dr_hot_standby_{false};
  std::atomic<bool> manual_override_{false};
  std::atomic<bool> manual_is_master_{true};

  std::atomic<bool> monitor_running_{false};
  std::thread monitor_thread_;
};

// 供上层模块调用的运行模式查询与切换接口
inline std::string GetCurrentMode() {
  return RoleManager::Instance().GetCurrentMode();
}

inline int SwitchMode(const std::string& mode) {
  return RoleManager::Instance().SwitchMode(mode);
}

}  // namespace xbrother
