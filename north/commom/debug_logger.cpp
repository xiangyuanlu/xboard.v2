#include "debug_logger.h"

#include "log/log.h"
DebugLogger::DebugLogger() {}

DebugLogger::~DebugLogger() {}
bool DebugLogger::Compare(const std::string& key) {
  if (time(0) > (timestamp_ + times_ * 60) || !is_debug_) {
    return false;
  }

  if (key.find(rid_key_) == std::string::npos) {
    return false;
  }

  return true;
}

void DebugLogger::StartDebug(const std::string& key, int ts) {
  rid_key_ = key;
  times_ = ts;
  is_debug_ = true;
  timestamp_ = time(0);
}
void DebugLogger::StopDebug() { is_debug_ = false; }
void DebugLogger::LogPrint(const std::string& id, std::shared_ptr<SpotValue> header, std::shared_ptr<std::vector<SpotValue>> body) {
  if (Compare(header->resource_id)) {
    OpInfo("client:{}, rid:{} , sts:{} , ts:{} , val:{} ", id, header->resource_id, header->status, header->timestamp, header->value);
  }
  for (const auto& spot : *body) {
    if (Compare(spot.resource_id)) {
      OpInfo("client:{}, rid:{} , sts:{} , ts:{} , val:{} ", id, spot.resource_id, spot.status, spot.timestamp, spot.value);
    }
  }
}
