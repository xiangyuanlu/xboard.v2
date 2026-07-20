#include "internal/pkg/ha/ha_util.h"

#include <arpa/inet.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <cstring>
#include <unordered_set>

namespace xbrother {

std::vector<std::string> GetLocalIPv4Addresses() {
  std::vector<std::string> ips;
  struct ifaddrs* if_list = nullptr;
  if (getifaddrs(&if_list) != 0 || if_list == nullptr) {
    return ips;
  }

  for (struct ifaddrs* it = if_list; it != nullptr; it = it->ifa_next) {
    if (it->ifa_addr == nullptr) continue;
    if (it->ifa_addr->sa_family != AF_INET) continue;
    auto* sin = reinterpret_cast<struct sockaddr_in*>(it->ifa_addr);
    char buf[INET_ADDRSTRLEN] = {0};
    if (inet_ntop(AF_INET, &sin->sin_addr, buf, INET_ADDRSTRLEN) == nullptr) {
      continue;
    }
    std::string ip(buf);
    if (ip == "127.0.0.1") continue;
    if (ip.compare(0, 8, "169.254.") == 0) continue;  // link-local
    ips.push_back(std::move(ip));
  }
  freeifaddrs(if_list);
  return ips;
}

std::string PickBackupIpFromHosts(const std::vector<std::string>& hosts,
                                  const std::vector<std::string>& local_ips) {
  if (hosts.empty()) return {};
  std::unordered_set<std::string> local_set(local_ips.begin(), local_ips.end());
  for (const auto& h : hosts) {
    if (local_set.find(h) == local_set.end()) {
      return h;
    }
  }
  return {};
}

}  // namespace xbrother
