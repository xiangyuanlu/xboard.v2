#include "internal/pkg/sync/sync_client.h"

#include <cinatra.hpp>
#include <nlohmann/json.hpp>

#include <chrono>
#include <utility>

#include "pkg/util/log/log.h"

namespace xbrother {

SyncClient::~SyncClient() { Stop(); }

void SyncClient::Init(const std::string& backup_ip, int backup_port,
                      int sync_interval_ms) {
  backup_ip_ = backup_ip;
  backup_port_ = backup_port;
  sync_interval_ms_ = sync_interval_ms > 0 ? sync_interval_ms : 60000;
}

void SyncClient::Start() {
  if (running_.exchange(true) || backup_ip_.empty() || backup_port_ <= 0) {
    return;
  }
  sync_thread_ = std::thread([this] { SyncLoop(); });
}

void SyncClient::Stop() {
  if (!running_.exchange(false)) {
    return;
  }
  if (sync_thread_.joinable()) {
    sync_thread_.join();
  }
  std::lock_guard<std::mutex> lock(pending_mutex_);
  latest_spots_.clear();
}

void SyncClient::PushChangedSpots(const std::vector<SpotValue>& spots) {
  if (spots.empty()) {
    return;
  }
  std::lock_guard<std::mutex> lock(pending_mutex_);
  for (const auto& spot : spots) {
    if (!spot.resource_id.empty()) {
      latest_spots_[spot.resource_id] = spot;
    }
  }
}

void SyncClient::SyncLoop() {
  while (running_.load()) {
    FlushPending();
    std::this_thread::sleep_for(std::chrono::milliseconds(sync_interval_ms_));
  }
  FlushPending();
}

void SyncClient::FlushPending() {
  std::vector<SpotValue> batch;
  {
    std::lock_guard<std::mutex> lock(pending_mutex_);
    if (latest_spots_.empty()) {
      return;
    }
    batch.reserve(latest_spots_.size());
    for (const auto& entry : latest_spots_) {
      batch.push_back(entry.second);
    }
    latest_spots_.clear();
  }

  nlohmann::json body;
  body["sync_end"] = 0;
  auto& arr = body["changed_spots"];
  uint64_t max_ts = 0;
  for (const auto& sv : batch) {
    nlohmann::json item;
    item["resource_id"] = sv.resource_id;
    item["value"] = sv.value;
    item["timestamp"] = sv.timestamp;
    item["status"] = static_cast<int>(sv.status);
    item["quality"] = sv.quality;
    arr.push_back(std::move(item));
    if (sv.timestamp > max_ts) {
      max_ts = sv.timestamp;
    }
  }
  body["sync_end"] = max_ts;

  const std::string url =
      "http://" + backup_ip_ + ":" + std::to_string(backup_port_) + "/sync/spots";
  auto cli = cinatra::client_factory::instance().new_client();
  std::shared_ptr<void> guard{nullptr, [&](auto&&) { cli->close(); }};
  auto resp = cli->post(url, body.dump(), cinatra::req_content_type::json, 30);
  if (resp.status != 200) {
    Warn("SyncClient POST {} failed status={}", url, resp.status);
    std::lock_guard<std::mutex> lock(pending_mutex_);
    for (const auto& spot : batch) {
      if (!spot.resource_id.empty() &&
          latest_spots_.find(spot.resource_id) == latest_spots_.end()) {
        latest_spots_[spot.resource_id] = spot;
      }
    }
  }
}

}  // namespace xbrother
