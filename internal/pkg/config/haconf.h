#pragma once

#include <string>

#include "third_party/xpack/json.h"

namespace xbrother {

// 容灾热备模式（ASCII 连字符，与 confd/collect_ke 模板一致）
inline constexpr const char* kHaModeDisasterRecoveryHotStandby =
    "disaster-recovery-hot-standby";

// 暂时关闭 xboard 节点间测点同步，保留同步实现供后续启用。
inline constexpr bool kEnableHaDataSync = false;

// 判定一个 ha_mode 字符串是否为"容灾热备"。
// 容忍 Unicode 连字符/破折号、大小写差异。
bool IsDisasterRecoveryHotStandbyMode(const std::string& mode);

// 主备配置，对应 xboard.json 中 ha 段（**仅运行参数**）。
//
// 注意：
//   - ha_mode 不在此处，由 collect_ke.json 的 ha.ha_mode 提供（confd 渲染）
//   - 备机 IP 由 collect_ke.json 的 ha.service_host 解析后排除本机得到
struct HAConf {
  std::string self_ha_addr;      // 本节点 HA 地址，格式 host:port
  std::string ha_addr;           // HA 协调服务地址，格式 host:port
  int backup_port{0};            // 备机 API 端口
  int sync_interval_ms{60000};   // 周期同步间隔（毫秒）
  std::string sync_auth_key;     // 同步鉴权密钥（预留）

  XPACK(O(self_ha_addr, ha_addr, backup_port, sync_interval_ms, sync_auth_key));
};

}  // namespace xbrother
