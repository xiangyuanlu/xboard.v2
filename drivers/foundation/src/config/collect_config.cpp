#include "collect_config.h"
CollectConfig::CollectConfig() {}
CollectConfig::~CollectConfig() {}

void CollectConfig::ConfigSet(const std::unordered_map<std::string, std::string> &config) { config_ = config; }
int CollectConfig::ConfigGet(const std::string &key, std::string &val) {
  if (config_.find(key) == config_.end()) return -1;
  val = config_.at(key);
  return 0;
}