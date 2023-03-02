#pragma once
#include <memory>
#include <string>

#include "pkg/boarddef/spot_value.h"
class DebugLogger {
  private:
  static DebugLogger* m_instance;
  DebugLogger(/* args */);
  ~DebugLogger();
  DebugLogger(const DebugLogger&) = delete;
  DebugLogger& operator=(const DebugLogger&) = delete;

  public:
  //单例
  static DebugLogger& GetInstance() {
    static DebugLogger instance;
    return instance;
  }

  public:
  void StartDebug(const std::string& key, int ts);
  void StopDebug();
  void LogPrint(const std::string& id,std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body);

  private:
  bool Compare(const std::string& key);

  private:
  uint64_t timestamp_;
  std::string rid_key_;
  int times_;  // mins
  bool is_debug_ = false;
};
