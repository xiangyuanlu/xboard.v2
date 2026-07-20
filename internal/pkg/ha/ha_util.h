#pragma once

#include <string>
#include <vector>

namespace xbrother {

// 枚举本机所有 IPv4 地址（排除 127.0.0.1 与 link-local 169.254.0.0/16）。
// 仅返回 AF_INET，不含 IPv6。
std::vector<std::string> GetLocalIPv4Addresses();

// 从主备机 host 列表中挑选"非本机"的那一台作为备机 IP。
// - hosts：通常是 collect_ke.json 中 ha.service_host 切分出的 2 台 IP；
//          也支持 1 台或多台
// - local_ips：本机所有 IP，用于排除
// 行为：
//   * 若 hosts 中存在不在 local_ips 中的项，取第一个返回；
//   * 若 hosts 全部命中本机或为空，返回空串（调用方需 fallback 或告警）
std::string PickBackupIpFromHosts(const std::vector<std::string>& hosts,
                                  const std::vector<std::string>& local_ips);

}  // namespace xbrother
