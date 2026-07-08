#pragma once

#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <unordered_map>
#include <vector>

#include "pkg/boarddef/spot_value.h"

namespace xbrother {

// HA 主备测点同步客户端：按同步周期将主机变化测点最新值推送到备机 API
class SyncClient {
 public:
  SyncClient() = default;
  ~SyncClient();

  void Init(const std::string& backup_ip, int backup_port, int sync_interval_ms);
  void Start();
  void Stop();

  void PushChangedSpots(const std::vector<SpotValue>& spots);

 private:
  void SyncLoop();
  void FlushPending();

  std::string backup_ip_;
  int backup_port_{0};
  int sync_interval_ms_{60000};

  std::atomic<bool> running_{false};
  std::thread sync_thread_;
  std::mutex pending_mutex_;
  std::unordered_map<std::string, SpotValue> latest_spots_;
};

}  // namespace xbrother
