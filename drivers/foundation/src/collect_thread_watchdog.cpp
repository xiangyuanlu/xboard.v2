#include "collect_thread_watchdog.h"

#include <pthread.h>

#include <chrono>
#include <exception>
#include <string>
#include <vector>

#include "config/collect_config.h"
#include "log/log.h"
#include "scheduler_worker.h"

CollectThreadWatchdogCenter& CollectThreadWatchdogCenter::Instance() {
  static CollectThreadWatchdogCenter center;
  return center;
}

CollectThreadWatchdogCenter::CollectThreadWatchdogCenter() {
  check_interval_ms_ = LoadConfigInt(
      "collect_thread_watchdog_check_interval_ms", 5000);
  if (check_interval_ms_ <= 0) {
    check_interval_ms_ = 5000;
  }
}

CollectThreadWatchdogCenter::~CollectThreadWatchdogCenter() { Stop(); }

void CollectThreadWatchdogCenter::Register(SchedulerWorker* worker) {
  if (worker == nullptr) return;
  {
    std::lock_guard<std::mutex> lock(mtx_workers_);
    workers_[worker].registered = true;
  }
  Start();
}

void CollectThreadWatchdogCenter::Unregister(SchedulerWorker* worker) {
  if (worker == nullptr) return;

  std::unique_lock<std::mutex> lock(mtx_workers_);
  auto it = workers_.find(worker);
  if (it == workers_.end()) return;

  it->second.registered = false;
  cv_workers_.wait(lock, [this, worker] {
    auto cur = workers_.find(worker);
    return cur == workers_.end() || cur->second.active_scans == 0;
  });

  workers_.erase(worker);
}

void CollectThreadWatchdogCenter::Start() {
  bool expected = false;
  if (!running_.compare_exchange_strong(expected, true)) return;

  stop_.store(false);
  thread_ = std::thread([this] { WatchdogLoop(); });
}

void CollectThreadWatchdogCenter::Stop() {
  if (!running_.load()) return;

  stop_.store(true);
  cv_stop_.notify_all();
  if (thread_.joinable()) {
    thread_.join();
  }
  running_.store(false);
}

void CollectThreadWatchdogCenter::WatchdogLoop() {
  pthread_setname_np(pthread_self(), "collect_wd");
  Info("collect thread watchdog center started, check_interval_ms:{}",
       check_interval_ms_);

  while (!stop_.load()) {
    {
      std::unique_lock<std::mutex> lock(mtx_stop_);
      cv_stop_.wait_for(lock, std::chrono::milliseconds(check_interval_ms_),
                        [this] { return stop_.load(); });
    }
    if (stop_.load()) break;

    std::vector<SchedulerWorker*> snapshot;
    {
      std::lock_guard<std::mutex> lock(mtx_workers_);
      for (auto& kv : workers_) {
        if (!kv.second.registered) continue;
        ++kv.second.active_scans;
        snapshot.emplace_back(kv.first);
      }
    }

    for (auto* worker : snapshot) {
      try {
        if (worker != nullptr) {
          worker->WatchdogScan();
        }
      } catch (const std::exception& e) {
        Error("collect thread watchdog scan failed:{}", e.what());
      } catch (...) {
        Error("collect thread watchdog scan failed");
      }
    }

    {
      std::lock_guard<std::mutex> lock(mtx_workers_);
      for (auto* worker : snapshot) {
        auto it = workers_.find(worker);
        if (it == workers_.end()) continue;
        if (it->second.active_scans > 0) {
          --it->second.active_scans;
        }
      }
    }
    cv_workers_.notify_all();
  }

  Info("collect thread watchdog center stopped");
}

int CollectThreadWatchdogCenter::LoadConfigInt(const std::string& key,
                                               int defaultValue) const {
  std::string value;
  if (CollectConfig::Instance().ConfigGet(key, value) != 0 || value.empty()) {
    return defaultValue;
  }

  try {
    int parsed = std::stoi(value);
    return parsed > 0 ? parsed : defaultValue;
  } catch (const std::exception& e) {
    Warn("invalid collect watchdog config {}, value:{}, use default:{}", key,
         value, defaultValue);
  } catch (...) {
    Warn("invalid collect watchdog config {}, value:{}, use default:{}", key,
         value, defaultValue);
  }
  return defaultValue;
}
