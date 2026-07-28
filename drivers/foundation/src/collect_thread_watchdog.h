#pragma once

#include <atomic>
#include <condition_variable>
#include <map>
#include <mutex>
#include <string>
#include <thread>

class SchedulerWorker;

class CollectThreadWatchdogCenter {
 public:
  static CollectThreadWatchdogCenter& Instance();

  void Register(SchedulerWorker* worker);
  void Unregister(SchedulerWorker* worker);

 private:
  struct WorkerEntry {
    bool registered = false;
    int active_scans = 0;
  };

  CollectThreadWatchdogCenter();
  ~CollectThreadWatchdogCenter();
  CollectThreadWatchdogCenter(const CollectThreadWatchdogCenter&) = delete;
  CollectThreadWatchdogCenter& operator=(const CollectThreadWatchdogCenter&) = delete;

  void Start();
  void Stop();
  void WatchdogLoop();
  int LoadConfigInt(const std::string& key, int defaultValue) const;

  std::mutex mtx_workers_;
  std::condition_variable cv_workers_;
  std::map<SchedulerWorker*, WorkerEntry> workers_;

  std::mutex mtx_stop_;
  std::condition_variable cv_stop_;
  std::thread thread_;
  std::atomic<bool> running_{false};
  std::atomic<bool> stop_{false};
  int check_interval_ms_{5000};
};
